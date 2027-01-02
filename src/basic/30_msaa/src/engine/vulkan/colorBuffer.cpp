#include "colorBuffer.hpp"

#include <stdexcept>

#include "logger.hpp"

ColorBuffer::ColorBuffer(const Device& device, vk::Format format, vk::Extent2D extent,
                         vk::SampleCountFlagBits samples)
{
    const vk::ImageCreateInfo imageInfo{
        .imageType = vk::ImageType::e2D,
        .format = format,
        .extent = {extent.width, extent.height, 1},
        .mipLevels = 1,
        .arrayLayers = 1,
        .samples = samples,
        .tiling = vk::ImageTiling::eOptimal,
        .usage = vk::ImageUsageFlagBits::eColorAttachment,
        .sharingMode = vk::SharingMode::eExclusive,
        .initialLayout = vk::ImageLayout::eUndefined};
    _image = vk::raii::Image(device.logicalDevice(), imageInfo);

    const auto requirements = _image.getMemoryRequirements();
    const auto properties = device.physicalDevice().getMemoryProperties();
    uint32_t memoryType = 0;
    for (; memoryType < properties.memoryTypeCount; ++memoryType)
    {
        if ((requirements.memoryTypeBits & (1u << memoryType)) &&
            (properties.memoryTypes[memoryType].propertyFlags & vk::MemoryPropertyFlagBits::eDeviceLocal))
        {
            break;
        }
    }
    if (memoryType == properties.memoryTypeCount)
    {
        throw std::runtime_error("no device-local memory for multisampled color attachment");
    }

    _memory = vk::raii::DeviceMemory(device.logicalDevice(), vk::MemoryAllocateInfo{
        .allocationSize = requirements.size, .memoryTypeIndex = memoryType});
    _image.bindMemory(*_memory, 0);
    _view = vk::raii::ImageView(device.logicalDevice(), vk::ImageViewCreateInfo{
        .image = *_image,
        .viewType = vk::ImageViewType::e2D,
        .format = format,
        .subresourceRange = {.aspectMask = vk::ImageAspectFlagBits::eColor, .levelCount = 1, .layerCount = 1}});

    Logger::log(LogLevel::Verbose, "[MSAA] Created ", extent.width, "x", extent.height,
                " color attachment at ", vk::to_string(samples));
}

void ColorBuffer::prepare(const vk::raii::CommandBuffer& commandBuffer) const
{
    const vk::ImageMemoryBarrier2 barrier{
        .srcStageMask = vk::PipelineStageFlagBits2::eColorAttachmentOutput,
        .srcAccessMask = vk::AccessFlagBits2::eColorAttachmentWrite,
        .dstStageMask = vk::PipelineStageFlagBits2::eColorAttachmentOutput,
        .dstAccessMask = vk::AccessFlagBits2::eColorAttachmentWrite,
        .oldLayout = vk::ImageLayout::eUndefined,
        .newLayout = vk::ImageLayout::eColorAttachmentOptimal,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = *_image,
        .subresourceRange = {.aspectMask = vk::ImageAspectFlagBits::eColor, .levelCount = 1, .layerCount = 1}};
    commandBuffer.pipelineBarrier2(vk::DependencyInfo{.imageMemoryBarrierCount = 1, .pImageMemoryBarriers = &barrier});
}
