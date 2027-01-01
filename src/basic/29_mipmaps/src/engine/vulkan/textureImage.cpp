#include "textureImage.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <stdexcept>

#include "buffer.hpp"
#include "logger.hpp"

namespace
{
struct TextureOptions
{
    vk::ImageTiling tiling;
    uint32_t levels;

    bool linearFiltering;
};

constexpr vk::ImageUsageFlags kBaseUsage = vk::ImageUsageFlagBits::eTransferDst | vk::ImageUsageFlagBits::eSampled;
constexpr vk::ImageUsageFlags kMipUsage = kBaseUsage | vk::ImageUsageFlagBits::eTransferSrc;

bool supportsImage(const Device& device, vk::Format format, vk::ImageTiling tiling,
                   vk::ImageUsageFlags usage, uint32_t width, uint32_t height, uint32_t levels)
{
    // Format feature bits alone do not guarantee that this extent and mip count
    // are supported for the requested tiling and usage combination.
    VkImageFormatProperties properties{};
    const auto result = vkGetPhysicalDeviceImageFormatProperties(
        static_cast<VkPhysicalDevice>(*device.physicalDevice()),
        static_cast<VkFormat>(format), VK_IMAGE_TYPE_2D, static_cast<VkImageTiling>(tiling),
        static_cast<VkImageUsageFlags>(usage), 0, &properties);
    return result == VK_SUCCESS && width <= properties.maxExtent.width &&
           height <= properties.maxExtent.height && levels <= properties.maxMipLevels &&
           (properties.sampleCounts & VK_SAMPLE_COUNT_1_BIT) != 0;
}

TextureOptions chooseTextureOptions(const Device& device, vk::Format format,
                                    uint32_t width, uint32_t height)
{
    const auto properties = device.physicalDevice().getFormatProperties(format);
    const uint32_t levels = static_cast<uint32_t>(std::bit_width(std::max(width, height)));
    const auto mipFeatures = vk::FormatFeatureFlagBits::eSampledImage |
                             vk::FormatFeatureFlagBits::eBlitSrc |
                             vk::FormatFeatureFlagBits::eBlitDst |
                             vk::FormatFeatureFlagBits::eSampledImageFilterLinear;

    // Prefer GPU-optimized tiling. Linear tiling is usable only when the
    // complete image configuration and linear-filtered blits are supported.
    for (const auto tiling : {vk::ImageTiling::eOptimal, vk::ImageTiling::eLinear})
    {
        const auto features = tiling == vk::ImageTiling::eOptimal
            ? properties.optimalTilingFeatures : properties.linearTilingFeatures;
        if (levels > 1 && (features & mipFeatures) == mipFeatures &&
            supportsImage(device, format, tiling, kMipUsage, width, height, levels))
            return {tiling, levels, true};
    }

    if (levels > 1)
        Logger::log(LogLevel::Warning, "[Texture] Mipmaps unavailable for ", width, "x", height,
                    "; using the base level");

    // A single-level texture can still use nearest sampling if linear filtering
    // is unavailable. Prefer optimal tiling for this path as well.
    for (const auto tiling : {vk::ImageTiling::eOptimal, vk::ImageTiling::eLinear})
    {
        const auto features = tiling == vk::ImageTiling::eOptimal
            ? properties.optimalTilingFeatures : properties.linearTilingFeatures;
        if ((features & vk::FormatFeatureFlagBits::eSampledImage) &&
            supportsImage(device, format, tiling, kBaseUsage, width, height, 1))
            return {tiling, 1, static_cast<bool>(features & vk::FormatFeatureFlagBits::eSampledImageFilterLinear)};
    }

    throw std::runtime_error("texture format does not support sampled image uploads");
}

uint32_t findImageMemory(const Device& device, uint32_t allowed)
{
    const auto properties = device.physicalDevice().getMemoryProperties();
    for (uint32_t i = 0; i < properties.memoryTypeCount; ++i)
        if ((allowed & (1u << i)) &&
            (properties.memoryTypes[i].propertyFlags & vk::MemoryPropertyFlagBits::eDeviceLocal))
            return i;

    // Linear images may require a memory type without the device-local flag.
    for (uint32_t i = 0; i < properties.memoryTypeCount; ++i)
        if (allowed & (1u << i))
            return i;

    throw std::runtime_error("no compatible image memory available");
}
}

TextureImage::TextureImage(const Device& device, const uint8_t* rgba, uint32_t width, uint32_t height)
{
    if (!rgba || width == 0 || height == 0)
        throw std::invalid_argument("invalid texture pixels");

    const auto options = chooseTextureOptions(device, _format, width, height);
    _mipLevels = options.levels;

    const vk::DeviceSize size = vk::DeviceSize(width) * height * 4;
    StagingBuffer staging(device, rgba, size);

    const vk::ImageCreateInfo imageInfo{
        .imageType = vk::ImageType::e2D,
        .format = _format,
        .extent = {width, height, 1},
        .mipLevels = _mipLevels,
        .arrayLayers = 1,
        .samples = vk::SampleCountFlagBits::e1,
        .tiling = options.tiling,
        .usage = _mipLevels > 1 ? kMipUsage : kBaseUsage,
        .sharingMode = vk::SharingMode::eExclusive,
        .initialLayout = vk::ImageLayout::eUndefined};

    _image = vk::raii::Image(device.logicalDevice(), imageInfo);
    const auto requirements = _image.getMemoryRequirements();
    _memory = vk::raii::DeviceMemory(device.logicalDevice(), vk::MemoryAllocateInfo{
        .allocationSize = requirements.size,
        .memoryTypeIndex = findImageMemory(device, requirements.memoryTypeBits)});
    _image.bindMemory(*_memory, 0);

    // Upload and generate the chain in one submission on the graphics queue.
    vk::raii::CommandPool pool(device.logicalDevice(), vk::CommandPoolCreateInfo{
        .flags = vk::CommandPoolCreateFlagBits::eTransient,
        .queueFamilyIndex = *device.queueFamilies().graphicsAndPresent});
    auto commands = vk::raii::CommandBuffers(device.logicalDevice(), vk::CommandBufferAllocateInfo{
        .commandPool = *pool, .level = vk::CommandBufferLevel::ePrimary, .commandBufferCount = 1});
    const auto& cmd = commands.front();

    cmd.begin({.flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit});
    transition(cmd, 0, _mipLevels, vk::ImageLayout::eUndefined, vk::ImageLayout::eTransferDstOptimal);
    copyFrom(cmd, staging.handle(), width, height);
    generateMipmaps(cmd, width, height);
    cmd.end();

    device.graphicsQueue().submit(vk::SubmitInfo{.commandBufferCount = 1, .pCommandBuffers = &*cmd}, nullptr);
    device.graphicsQueue().waitIdle();

    const vk::ImageViewCreateInfo viewInfo{
        .image = *_image,
        .viewType = vk::ImageViewType::e2D,
        .format = _format,
        .subresourceRange = {.aspectMask = vk::ImageAspectFlagBits::eColor, .levelCount = _mipLevels, .layerCount = 1}};
    _view = vk::raii::ImageView(device.logicalDevice(), viewInfo);

    const auto filter = options.linearFiltering ? vk::Filter::eLinear : vk::Filter::eNearest;
    const vk::SamplerCreateInfo samplerInfo{
        .magFilter = filter,
        .minFilter = filter,
        .mipmapMode = options.linearFiltering ? vk::SamplerMipmapMode::eLinear : vk::SamplerMipmapMode::eNearest,
        .addressModeU = vk::SamplerAddressMode::eRepeat,
        .addressModeV = vk::SamplerAddressMode::eRepeat,
        .addressModeW = vk::SamplerAddressMode::eRepeat,
        .minLod = 0.0F,
        .maxLod = static_cast<float>(_mipLevels - 1)};
    _sampler = vk::raii::Sampler(device.logicalDevice(), samplerInfo);

    Logger::log(LogLevel::Verbose, "[Texture] Uploaded ", width, "x", height, " with ",
                _mipLevels, " mip levels, tiling ", vk::to_string(options.tiling));
}

vk::DescriptorImageInfo TextureImage::descriptorInfo() const
{
    return {.sampler = *_sampler, .imageView = *_view, .imageLayout = vk::ImageLayout::eShaderReadOnlyOptimal};
}

void TextureImage::generateMipmaps(const vk::raii::CommandBuffer& cmd, uint32_t width, uint32_t height) const
{
    for (uint32_t level = 1; level < _mipLevels; ++level)
    {
        const uint32_t nextWidth = std::max(1u, width / 2);
        const uint32_t nextHeight = std::max(1u, height / 2);

        // The previous upload or blit wrote this level. Make it readable
        // before using it as the source of the next blit.
        transition(cmd, level - 1, 1, vk::ImageLayout::eTransferDstOptimal, vk::ImageLayout::eTransferSrcOptimal);
        blitLevel(cmd, level, width, height, nextWidth, nextHeight);
        transition(cmd, level - 1, 1, vk::ImageLayout::eTransferSrcOptimal, vk::ImageLayout::eShaderReadOnlyOptimal);
        width = nextWidth;
        height = nextHeight;
    }

    // The final level was never used as a blit source. This also handles
    // single-level textures, including the unsupported-mipmap fallback.
    transition(cmd, _mipLevels - 1, 1, vk::ImageLayout::eTransferDstOptimal, vk::ImageLayout::eShaderReadOnlyOptimal);
}

void TextureImage::blitLevel(const vk::raii::CommandBuffer& cmd, uint32_t level,
                             uint32_t width, uint32_t height, uint32_t nextWidth, uint32_t nextHeight) const
{
    const vk::ImageBlit blit{
        .srcSubresource = {.aspectMask = vk::ImageAspectFlagBits::eColor, .mipLevel = level - 1, .layerCount = 1},
        .srcOffsets = std::array<vk::Offset3D, 2>{{{0, 0, 0}, {static_cast<int32_t>(width), static_cast<int32_t>(height), 1}}},
        .dstSubresource = {.aspectMask = vk::ImageAspectFlagBits::eColor, .mipLevel = level, .layerCount = 1},
        .dstOffsets = std::array<vk::Offset3D, 2>{{{0, 0, 0}, {static_cast<int32_t>(nextWidth), static_cast<int32_t>(nextHeight), 1}}}};
    cmd.blitImage(*_image, vk::ImageLayout::eTransferSrcOptimal, *_image,
                  vk::ImageLayout::eTransferDstOptimal, blit, vk::Filter::eLinear);
}

void TextureImage::transition(const vk::raii::CommandBuffer& cmd, uint32_t baseLevel, uint32_t levelCount,
                              vk::ImageLayout oldLayout, vk::ImageLayout newLayout) const
{
    vk::ImageMemoryBarrier2 barrier{
        .oldLayout = oldLayout,
        .newLayout = newLayout,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = *_image,
        .subresourceRange = {.aspectMask = vk::ImageAspectFlagBits::eColor, .baseMipLevel = baseLevel,
                             .levelCount = levelCount, .layerCount = 1}};

    if (oldLayout == vk::ImageLayout::eUndefined && newLayout == vk::ImageLayout::eTransferDstOptimal)
    {
        barrier.srcStageMask = vk::PipelineStageFlagBits2::eTopOfPipe;
        barrier.dstStageMask = vk::PipelineStageFlagBits2::eTransfer;
        barrier.dstAccessMask = vk::AccessFlagBits2::eTransferWrite;
    }
    else if (oldLayout == vk::ImageLayout::eTransferDstOptimal && newLayout == vk::ImageLayout::eTransferSrcOptimal)
    {
        barrier.srcStageMask = vk::PipelineStageFlagBits2::eTransfer;
        barrier.srcAccessMask = vk::AccessFlagBits2::eTransferWrite;
        barrier.dstStageMask = vk::PipelineStageFlagBits2::eTransfer;
        barrier.dstAccessMask = vk::AccessFlagBits2::eTransferRead;
    }
    else if ((oldLayout == vk::ImageLayout::eTransferSrcOptimal || oldLayout == vk::ImageLayout::eTransferDstOptimal) &&
             newLayout == vk::ImageLayout::eShaderReadOnlyOptimal)
    {
        barrier.srcStageMask = vk::PipelineStageFlagBits2::eTransfer;
        barrier.srcAccessMask = oldLayout == vk::ImageLayout::eTransferSrcOptimal
            ? vk::AccessFlagBits2::eTransferRead : vk::AccessFlagBits2::eTransferWrite;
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
