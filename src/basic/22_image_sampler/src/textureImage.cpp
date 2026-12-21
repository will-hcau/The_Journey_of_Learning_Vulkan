#include "textureImage.hpp"

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>

#include "buffer.hpp"
#include "log.h"

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

namespace
{
// stb returns bytes and a source channel count, not a Vulkan format.
// Map the decoded channel count to the corresponding Vulkan format.
vk::Format decodedFormat(int channels)
{
    switch (channels)
    {
    case STBI_grey: return vk::Format::eR8Srgb;
    case STBI_rgb: return vk::Format::eR8G8B8Srgb;
    case STBI_rgb_alpha: return vk::Format::eR8G8B8A8Srgb;
    default: throw std::invalid_argument("unsupported decoded channel count");
    }
}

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

TextureImage::TextureImage(const Device& device, const std::filesystem::path& path)
{
    int width = 0, height = 0, sourceChannels = 0;
    const std::string filename = path.string();
    std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
        stbi_load(filename.c_str(), &width, &height, &sourceChannels, 0), &stbi_image_free);
    if (!pixels)
        throw std::runtime_error("failed to load texture: " + filename);
    if (width <= 0 || height <= 0)
        throw std::runtime_error("invalid texture dimensions");

    const auto supportsFormat = [&device](vk::Format format) {
        const auto features = device.physicalDevice().getFormatProperties(format).optimalTilingFeatures;
        const auto required = vk::FormatFeatureFlagBits::eSampledImage |
                              vk::FormatFeatureFlagBits::eSampledImageFilterLinear |
                              vk::FormatFeatureFlagBits::eTransferDst;
        return (features & required) == required;
    };

    // Preserve RGB or RGBA when supported. Expand other channel layouts and
    // unsupported RGB formats to RGBA for consistent sampling.
    int outputChannels = sourceChannels;
    if (sourceChannels == STBI_rgb_alpha ||
        (sourceChannels == STBI_rgb && supportsFormat(decodedFormat(STBI_rgb))))
    {
        _format = decodedFormat(outputChannels);
    }
    else
    {
        outputChannels = STBI_rgb_alpha;
        pixels.reset(stbi_load(filename.c_str(), &width, &height, &sourceChannels, outputChannels));
        if (!pixels)
            throw std::runtime_error("failed to convert texture: " + filename);
        _format = decodedFormat(outputChannels);
    }
    if (!supportsFormat(_format))
        throw std::runtime_error("texture format does not support linear sampling and transfer");

    const auto imageWidth = static_cast<uint32_t>(width);
    const auto imageHeight = static_cast<uint32_t>(height);
    const vk::DeviceSize size = vk::DeviceSize(imageWidth) * imageHeight * outputChannels;
    StagingBuffer staging(device, pixels.get(), size);
    pixels.reset();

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

    // Filter within the single mip level. Clamp UVs at the image edges and
    // leave anisotropy disabled so the sampler needs no optional device feature.
    const vk::SamplerCreateInfo samplerInfo{
        .magFilter = vk::Filter::eLinear,
        .minFilter = vk::Filter::eLinear,
        .mipmapMode = vk::SamplerMipmapMode::eNearest,
        .addressModeU = vk::SamplerAddressMode::eClampToEdge,
        .addressModeV = vk::SamplerAddressMode::eClampToEdge,
        .addressModeW = vk::SamplerAddressMode::eClampToEdge};
    _sampler = vk::raii::Sampler(device.logicalDevice(), samplerInfo);
    LOG_INFO("Image loaded and uploaded successfully: " << path);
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
