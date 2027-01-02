#include "commandBuffer.hpp"

#include <array>
#include <stdexcept>
#include <utility>

#include "descriptorSets.hpp"
#include "logger.hpp"

namespace
{
void transitionImage(const vk::raii::CommandBuffer& commandBuffer, vk::Image image,
                     vk::ImageLayout oldLayout, vk::ImageLayout newLayout,
                     vk::AccessFlags2 sourceAccess, vk::AccessFlags2 destinationAccess,
                     vk::PipelineStageFlags2 sourceStage, vk::PipelineStageFlags2 destinationStage)
{
    const vk::ImageMemoryBarrier2 barrier{
        .srcStageMask = sourceStage,
        .srcAccessMask = sourceAccess,
        .dstStageMask = destinationStage,
        .dstAccessMask = destinationAccess,
        .oldLayout = oldLayout,
        .newLayout = newLayout,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = image,
        .subresourceRange = {
            .aspectMask = vk::ImageAspectFlagBits::eColor,
            .levelCount = 1,
            .layerCount = 1}};

    const vk::DependencyInfo dependencyInfo{
        .imageMemoryBarrierCount = 1,
        .pImageMemoryBarriers = &barrier};
    commandBuffer.pipelineBarrier2(dependencyInfo);
}

void beginRendering(const vk::raii::CommandBuffer& commandBuffer, const Swapchain& swapchain,
                    uint32_t imageIndex, const ColorBuffer* colorBuffer, const DepthBuffer& depthBuffer)
{
    vk::ClearValue clearColor;
    clearColor.color = vk::ClearColorValue{std::array<float, 4>{0.0F, 0.0F, 0.0F, 1.0F}};

    vk::RenderingAttachmentInfo colorAttachment{
        .imageView = colorBuffer ? *colorBuffer->view() : *swapchain.imageViews()[imageIndex],
        .imageLayout = vk::ImageLayout::eColorAttachmentOptimal,
        .loadOp = vk::AttachmentLoadOp::eClear,
        .storeOp = colorBuffer ? vk::AttachmentStoreOp::eDontCare : vk::AttachmentStoreOp::eStore,
        .clearValue = clearColor};
    if (colorBuffer)
    {
        colorAttachment.resolveMode = vk::ResolveModeFlagBits::eAverage;
        colorAttachment.resolveImageView = *swapchain.imageViews()[imageIndex];
        colorAttachment.resolveImageLayout = vk::ImageLayout::eColorAttachmentOptimal;
    }

    // Clear to the far plane so the first visible fragment can pass.
    vk::ClearValue clearDepth;
    clearDepth.depthStencil = vk::ClearDepthStencilValue{1.0F, 0};
    const vk::RenderingAttachmentInfo depthAttachment{
        .imageView = *depthBuffer.view(),
        .imageLayout = vk::ImageLayout::eDepthAttachmentOptimal,
        .loadOp = vk::AttachmentLoadOp::eClear,
        .storeOp = vk::AttachmentStoreOp::eDontCare,
        .clearValue = clearDepth};

    const vk::RenderingInfo renderingInfo{
        .renderArea = {.offset = {0, 0}, .extent = swapchain.extent()},
        .layerCount = 1,
        .colorAttachmentCount = 1,
        .pColorAttachments = &colorAttachment,
        .pDepthAttachment = &depthAttachment};

    commandBuffer.beginRendering(renderingInfo);

}

void bindPipeline(const vk::raii::CommandBuffer& commandBuffer, const GraphicsPipeline& pipeline, vk::Extent2D extent)
{
    commandBuffer.bindPipeline(vk::PipelineBindPoint::eGraphics, *pipeline.pipeline());
    // Keep positive Y up without changing the projection matrix.
    commandBuffer.setViewport(0, vk::Viewport{
        0.0F, static_cast<float>(extent.height), static_cast<float>(extent.width),
        -static_cast<float>(extent.height), 0.0F, 1.0F});
    commandBuffer.setScissor(0, vk::Rect2D{{0, 0}, extent});
}

void drawInstance(const vk::raii::CommandBuffer& commandBuffer, const GraphicsPipeline& pipeline,
                  uint32_t frameIndex, const DrawCommand& instance)
{
    commandBuffer.bindVertexBuffers(0, *instance.vertices->handle(), vk::DeviceSize{0});
    commandBuffer.bindIndexBuffer(*instance.indices->handle(), 0, vk::IndexType::eUint32);
    commandBuffer.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, *pipeline.layout(),
                                     0, *instance.descriptors->set(frameIndex, instance.materialIndex), {});
    commandBuffer.pushConstants(*pipeline.layout(), vk::ShaderStageFlagBits::eVertex,
                                0, sizeof(glm::mat4), &instance.worldTransform);
    commandBuffer.drawIndexed(instance.indexCount, 1, instance.firstIndex, 0, 0);
}
}

CommandBuffer::CommandBuffer(const Device& device, uint32_t framesInFlight)
    : _device(device)
{
    // Command buffers are submitted to the graphics queue, so the pool must
    // use the queue family selected for graphics and presentation.
    const vk::CommandPoolCreateInfo poolInfo{
        .flags = vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
        .queueFamilyIndex = *_device.queueFamilies().graphicsAndPresent};

    _pool = vk::raii::CommandPool(_device.logicalDevice(), poolInfo);

    // Each in-flight frame gets its own buffer, so the CPU can record a later
    // frame while the GPU is still executing an earlier one.
    const vk::CommandBufferAllocateInfo allocationInfo{
        .commandPool = *_pool,
        .level = vk::CommandBufferLevel::ePrimary,
        .commandBufferCount = framesInFlight};

    _buffers = vk::raii::CommandBuffers(_device.logicalDevice(), allocationInfo);
    Logger::log(LogLevel::Debug, "[Commands] Allocated ", framesInFlight, " frame command buffers");
}

const vk::raii::CommandBuffer& CommandBuffer::buffer(uint32_t frameIndex) const
{
    if (frameIndex >= _buffers.size())
        throw std::out_of_range("frame command-buffer index is out of range");
    return _buffers[frameIndex];
}

void CommandBuffer::reset()
{
    // Discard recorded references to the old swapchain image views before they are destroyed.
    for (const auto& commandBuffer : _buffers)
        commandBuffer.reset({});
}

void CommandBuffer::record(
    uint32_t frameIndex,
    uint32_t imageIndex,
    const Swapchain& swapchain,
    const GraphicsPipeline& graphicsPipeline,
    const ColorBuffer* colorBuffer,
    const DepthBuffer& depthBuffer,
    const std::vector<DrawCommand>& instances)
{
    if (frameIndex >= _buffers.size())
        throw std::out_of_range("frame command-buffer index is out of range");
    if (imageIndex >= swapchain.images().size())
        throw std::out_of_range("swap-chain image index is out of range");

    const auto& commandBuffer = _buffers[frameIndex];

    // Begin recording a fresh command sequence for this swap-chain image.
    commandBuffer.begin({});

    // Prepare the swap-chain image for use as a color attachment.
    // Previous color contents are discarded because the attachment is cleared.
    transitionImage(commandBuffer, swapchain.images()[imageIndex],
        vk::ImageLayout::eUndefined,
        vk::ImageLayout::eColorAttachmentOptimal,
        {}, vk::AccessFlagBits2::eColorAttachmentWrite,
        vk::PipelineStageFlagBits2::eTopOfPipe,
        vk::PipelineStageFlagBits2::eColorAttachmentOutput);

    if (colorBuffer)
    {
        colorBuffer->prepare(commandBuffer);
    }
    depthBuffer.prepare(commandBuffer);

    // Dynamic rendering binds the current image view and this frame slot's depth view.
    beginRendering(commandBuffer, swapchain, imageIndex, colorBuffer, depthBuffer);

    bindPipeline(commandBuffer, graphicsPipeline, swapchain.extent());
    // Each draw selects its material descriptors and sends its world matrix as a push constant.
    for (const auto& instance : instances)
        drawInstance(commandBuffer, graphicsPipeline, frameIndex, instance);

    commandBuffer.endRendering();

    // Make the rendered image ready for presentation.
    // Presentation requires the rendered image to be in the present layout.
    transitionImage(commandBuffer, swapchain.images()[imageIndex],
        vk::ImageLayout::eColorAttachmentOptimal,
        vk::ImageLayout::ePresentSrcKHR,
        vk::AccessFlagBits2::eColorAttachmentWrite, {},
        vk::PipelineStageFlagBits2::eColorAttachmentOutput,
        vk::PipelineStageFlagBits2::eBottomOfPipe);

    commandBuffer.end();
}
