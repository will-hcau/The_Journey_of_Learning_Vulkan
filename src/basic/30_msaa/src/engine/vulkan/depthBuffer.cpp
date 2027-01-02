#include "depthBuffer.hpp"
#include "logger.hpp"

#include <array>
#include <stdexcept>

vk::Format DepthBuffer::findFormat(const Device& device)
{
    // Prefer floating-point depth. Depth-only formats keep the aspect mask simple.
    for (const auto format : std::array{vk::Format::eD32Sfloat, vk::Format::eD16Unorm})
    {
        const auto features = device.physicalDevice().getFormatProperties(format).optimalTilingFeatures;
        if (features & vk::FormatFeatureFlagBits::eDepthStencilAttachment)
            return format;
    }
    throw std::runtime_error("no supported depth attachment format");
}

DepthBuffer::DepthBuffer(const Device& device, vk::Extent2D extent, vk::SampleCountFlagBits samples)
    : _format(findFormat(device))
{
    const vk::ImageCreateInfo imageInfo{
        .imageType = vk::ImageType::e2D,
        .format = _format,
        .extent = {extent.width, extent.height, 1},
        .mipLevels = 1,
        .arrayLayers = 1,
        .samples = samples,
        .tiling = vk::ImageTiling::eOptimal,
        .usage = vk::ImageUsageFlagBits::eDepthStencilAttachment,
        .sharingMode = vk::SharingMode::eExclusive,
        .initialLayout = vk::ImageLayout::eUndefined};
    _image = vk::raii::Image(device.logicalDevice(), imageInfo);

    const auto requirements = _image.getMemoryRequirements();
    const auto properties = device.physicalDevice().getMemoryProperties();
    uint32_t memoryType = 0;
    for (; memoryType < properties.memoryTypeCount; ++memoryType)
        if ((requirements.memoryTypeBits & (1u << memoryType)) &&
            (properties.memoryTypes[memoryType].propertyFlags & vk::MemoryPropertyFlagBits::eDeviceLocal))
            break;
    if (memoryType == properties.memoryTypeCount)
        throw std::runtime_error("no device-local memory for depth attachment");

    _memory = vk::raii::DeviceMemory(device.logicalDevice(), vk::MemoryAllocateInfo{
        .allocationSize = requirements.size, .memoryTypeIndex = memoryType});
    _image.bindMemory(*_memory, 0);

    _view = vk::raii::ImageView(device.logicalDevice(), vk::ImageViewCreateInfo{
        .image = *_image,
        .viewType = vk::ImageViewType::e2D,
        .format = _format,
        .subresourceRange = {.aspectMask = vk::ImageAspectFlagBits::eDepth, .levelCount = 1, .layerCount = 1}});
    Logger::log(LogLevel::Verbose, "[Depth] Created ", extent.width, "x", extent.height,
                " attachment with format ", vk::to_string(_format));

}

void DepthBuffer::prepare(const vk::raii::CommandBuffer& commandBuffer) const
{
    // A frame fence protects reuse of this slot. The barrier orders prior depth
    // writes before the new clear/tests, even though old contents are discarded.
    const auto tests = vk::PipelineStageFlagBits2::eEarlyFragmentTests |
                       vk::PipelineStageFlagBits2::eLateFragmentTests;
    const vk::ImageMemoryBarrier2 barrier{
        .srcStageMask = tests,
        .srcAccessMask = vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
        .dstStageMask = tests,
        .dstAccessMask = vk::AccessFlagBits2::eDepthStencilAttachmentRead |
                         vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
        .oldLayout = vk::ImageLayout::eUndefined,
        .newLayout = vk::ImageLayout::eDepthAttachmentOptimal,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = *_image,
        .subresourceRange = {.aspectMask = vk::ImageAspectFlagBits::eDepth, .levelCount = 1, .layerCount = 1}};
    commandBuffer.pipelineBarrier2(vk::DependencyInfo{.imageMemoryBarrierCount = 1, .pImageMemoryBarriers = &barrier});
}
