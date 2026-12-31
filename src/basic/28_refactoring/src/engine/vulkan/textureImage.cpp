#include "textureImage.hpp"

#include <cstdint>
#include <stdexcept>

#include "buffer.hpp"
#include "logger.hpp"

namespace
{
uint32_t findImageMemory(const Device& device, uint32_t allowed)
{
    const auto properties = device.physicalDevice().getMemoryProperties();
    for (uint32_t i = 0; i < properties.memoryTypeCount; ++i)
        if ((allowed & (1u << i)) &&
            (properties.memoryTypes[i].propertyFlags & vk::MemoryPropertyFlagBits::eDeviceLocal))
            return i;
    throw std::runtime_error("no device-local image memory available");
}
}

TextureImage::TextureImage(const Device& device, const uint8_t* rgba, uint32_t imageWidth, uint32_t imageHeight)
{
    if (!rgba || imageWidth == 0 || imageHeight == 0)
        throw std::invalid_argument("invalid texture pixels");

    _format = vk::Format::eR8G8B8A8Srgb;
    const auto features = device.physicalDevice().getFormatProperties(_format).optimalTilingFeatures;
    const auto required = vk::FormatFeatureFlagBits::eSampledImage |
                          vk::FormatFeatureFlagBits::eSampledImageFilterLinear |
                          vk::FormatFeatureFlagBits::eTransferDst;
    if ((features & required) != required)
        throw std::runtime_error("texture format does not support linear sampling and transfer");

    const vk::DeviceSize size = vk::DeviceSize(imageWidth) * imageHeight * 4;
    StagingBuffer staging(device, rgba, size);

    const vk::ImageCreateInfo imageInfo{
        .imageType = vk::ImageType::e2D,
        .format = _format,
        .extent = {imageWidth, imageHeight, 1},
        .mipLevels = 1,
        .arrayLayers = 1,
        .samples = vk::SampleCountFlagBits::e1,
        .tiling = vk::ImageTiling::eOptimal,
        .usage = vk::ImageUsageFlagBits::eTransferDst | vk::ImageUsageFlagBits::eSampled,
        .sharingMode = vk::SharingMode::eExclusive,
        .initialLayout = vk::ImageLayout::eUndefined};

    _image = vk::raii::Image(device.logicalDevice(), imageInfo);

    const auto requirements = _image.getMemoryRequirements();
    _memory = vk::raii::DeviceMemory(device.logicalDevice(), vk::MemoryAllocateInfo{
        .allocationSize = requirements.size,
        .memoryTypeIndex = findImageMemory(device, requirements.memoryTypeBits)});
    _image.bindMemory(*_memory, 0);

    // Upload through a staging buffer, then transition the image for shader sampling.
    // Record both transitions and the copy in one submission.
    vk::raii::CommandPool pool(device.logicalDevice(), vk::CommandPoolCreateInfo{
        .flags = vk::CommandPoolCreateFlagBits::eTransient,
        .queueFamilyIndex = *device.queueFamilies().graphicsAndPresent});
    auto commands = vk::raii::CommandBuffers(device.logicalDevice(), vk::CommandBufferAllocateInfo{
        .commandPool = *pool, .level = vk::CommandBufferLevel::ePrimary, .commandBufferCount = 1});
    const auto& cmd = commands.front();

    cmd.begin({.flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit});
    transition(cmd, vk::ImageLayout::eUndefined, vk::ImageLayout::eTransferDstOptimal);
    copyFrom(cmd, staging.handle(), imageWidth, imageHeight);
    transition(cmd, vk::ImageLayout::eTransferDstOptimal, vk::ImageLayout::eShaderReadOnlyOptimal);
    cmd.end();

    device.graphicsQueue().submit(vk::SubmitInfo{.commandBufferCount = 1, .pCommandBuffers = &*cmd}, nullptr);

    // The staging buffer and command pool must live until the GPU finishes.
    device.graphicsQueue().waitIdle();

    // The view selects the only mip level and array layer of the uploaded image.
    const vk::ImageViewCreateInfo viewInfo{
        .image = *_image,
        .viewType = vk::ImageViewType::e2D,
        .format = _format,
        .subresourceRange = {.aspectMask = vk::ImageAspectFlagBits::eColor, .levelCount = 1, .layerCount = 1}};
    _view = vk::raii::ImageView(device.logicalDevice(), viewInfo);

    // Filter within the single mip level. Repeat UVs outside the image and
    // leave anisotropy disabled so the sampler needs no optional device feature.
    const vk::SamplerCreateInfo samplerInfo{
        .magFilter = vk::Filter::eLinear,
        .minFilter = vk::Filter::eLinear,
        .mipmapMode = vk::SamplerMipmapMode::eNearest,
        .addressModeU = vk::SamplerAddressMode::eRepeat,
        .addressModeV = vk::SamplerAddressMode::eRepeat,
        .addressModeW = vk::SamplerAddressMode::eRepeat};
    _sampler = vk::raii::Sampler(device.logicalDevice(), samplerInfo);
    Logger::log(LogLevel::Verbose, "[Texture] Uploaded ", imageWidth, "x", imageHeight, " pixels");

}

vk::DescriptorImageInfo TextureImage::descriptorInfo() const
{
    // The upload already transitioned the image to this layout.
    return {.sampler = *_sampler, .imageView = *_view, .imageLayout = vk::ImageLayout::eShaderReadOnlyOptimal};
}

void TextureImage::transition(const vk::raii::CommandBuffer& cmd, vk::ImageLayout oldLayout,
                       vk::ImageLayout newLayout) const
{
    vk::ImageMemoryBarrier2 barrier{
        .oldLayout = oldLayout,
        .newLayout = newLayout,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = *_image,
        .subresourceRange = {.aspectMask = vk::ImageAspectFlagBits::eColor, .levelCount = 1, .layerCount = 1}};

    if (oldLayout == vk::ImageLayout::eUndefined && newLayout == vk::ImageLayout::eTransferDstOptimal)
    {
        barrier.srcStageMask = vk::PipelineStageFlagBits2::eTopOfPipe;
        barrier.dstStageMask = vk::PipelineStageFlagBits2::eTransfer;
        barrier.dstAccessMask = vk::AccessFlagBits2::eTransferWrite;
    }
    else if (oldLayout == vk::ImageLayout::eTransferDstOptimal && newLayout == vk::ImageLayout::eShaderReadOnlyOptimal)
    {
        barrier.srcStageMask = vk::PipelineStageFlagBits2::eTransfer;
        barrier.srcAccessMask = vk::AccessFlagBits2::eTransferWrite;
        barrier.dstStageMask = vk::PipelineStageFlagBits2::eFragmentShader;
        barrier.dstAccessMask = vk::AccessFlagBits2::eShaderRead;
    }
    else
        throw std::invalid_argument("unsupported image layout transition");

    cmd.pipelineBarrier2(vk::DependencyInfo{.imageMemoryBarrierCount = 1, .pImageMemoryBarriers = &barrier});
}

void TextureImage::copyFrom(const vk::raii::CommandBuffer& cmd, const vk::raii::Buffer& buffer,
                     uint32_t width, uint32_t height) const
{
    const vk::BufferImageCopy region{
        .imageSubresource = {.aspectMask = vk::ImageAspectFlagBits::eColor, .layerCount = 1},
        .imageExtent = {width, height, 1}};
    cmd.copyBufferToImage(*buffer, *_image, vk::ImageLayout::eTransferDstOptimal, region);
}
