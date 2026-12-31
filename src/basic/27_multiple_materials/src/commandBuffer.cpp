#include "commandBuffer.hpp"

#include <array>
#include <stdexcept>
#include <utility>

#include "log.h"
#include "descriptorSets.hpp"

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

    LOG_INFO("Command pool and primary command buffer created.");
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
    const VertexBuffer& vertexBuffer,
    const IndexBuffer& indexBuffer,
    const DescriptorSets& descriptorSets,
    const DepthBuffer& depthBuffer,
    const std::vector<MeshInstance>& instances)
{
    if (frameIndex >= _buffers.size())
        throw std::out_of_range("frame command-buffer index is out of range");
    if (imageIndex >= swapchain.images().size())
        throw std::out_of_range("swap-chain image index is out of range");

    const auto& commandBuffer = _buffers[frameIndex];

    // Begin recording a fresh command sequence for this swap-chain image.
    commandBuffer.begin({});

    const auto transitionImage = [&commandBuffer, &swapchain, imageIndex](
                                     vk::ImageLayout oldLayout,
                                     vk::ImageLayout newLayout,
                                     vk::AccessFlags2 sourceAccess,
                                     vk::AccessFlags2 destinationAccess,
                                     vk::PipelineStageFlags2 sourceStage,
                                     vk::PipelineStageFlags2 destinationStage) {
        // Synchronize access and change the image layout in one barrier.
        const vk::ImageMemoryBarrier2 barrier{
            .srcStageMask = sourceStage,
            .srcAccessMask = sourceAccess,
            .dstStageMask = destinationStage,
            .dstAccessMask = destinationAccess,
            .oldLayout = oldLayout,
            .newLayout = newLayout,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image = swapchain.images()[imageIndex],
            .subresourceRange = {
                .aspectMask = vk::ImageAspectFlagBits::eColor,
                .levelCount = 1,
                .layerCount = 1}};

        const vk::DependencyInfo dependencyInfo{
            .imageMemoryBarrierCount = 1,
            .pImageMemoryBarriers = &barrier};
        commandBuffer.pipelineBarrier2(dependencyInfo);
    };

    // Prepare the swap-chain image for use as a color attachment.
    transitionImage(
        vk::ImageLayout::eUndefined,
        vk::ImageLayout::eColorAttachmentOptimal,
        {}, vk::AccessFlagBits2::eColorAttachmentWrite,
        vk::PipelineStageFlagBits2::eTopOfPipe,
        vk::PipelineStageFlagBits2::eColorAttachmentOutput);

    depthBuffer.prepare(commandBuffer);

    vk::ClearValue clearColor;
    clearColor.color = vk::ClearColorValue{std::array<float, 4>{0.0F, 0.0F, 0.0F, 1.0F}};

    const vk::RenderingAttachmentInfo colorAttachment{
        .imageView = *swapchain.imageViews()[imageIndex],
        .imageLayout = vk::ImageLayout::eColorAttachmentOptimal,
        .loadOp = vk::AttachmentLoadOp::eClear,
        .storeOp = vk::AttachmentStoreOp::eStore,
        .clearValue = clearColor};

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

    // Bind the pipeline and dynamic viewport state before drawing.
    commandBuffer.bindPipeline(vk::PipelineBindPoint::eGraphics, *graphicsPipeline.pipeline());
    commandBuffer.bindVertexBuffers(0, *vertexBuffer.handle(), vk::DeviceSize{0});
    commandBuffer.bindIndexBuffer(*indexBuffer.handle(), 0, vk::IndexType::eUint32);
    // Keep positive Y up without changing the projection matrix.
    commandBuffer.setViewport(0, vk::Viewport{
                                0.0F, static_cast<float>(swapchain.extent().height),
                                static_cast<float>(swapchain.extent().width),
                                -static_cast<float>(swapchain.extent().height),
                                0.0F, 1.0F});
    commandBuffer.setScissor(0, vk::Rect2D{{0, 0}, swapchain.extent()});

    // Each draw selects its material and world matrix while sharing GPU buffers.
    for (const auto& instance : instances)
    {
        commandBuffer.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, *graphicsPipeline.layout(),
                                         0, *descriptorSets.set(frameIndex, instance.materialIndex), {});
        commandBuffer.pushConstants(*graphicsPipeline.layout(), vk::ShaderStageFlagBits::eVertex,
                                    0, sizeof(glm::mat4), &instance.worldTransform);
        commandBuffer.drawIndexed(instance.indexCount, 1, instance.firstIndex, 0, 0);
    }

    commandBuffer.endRendering();

    // Make the rendered image ready for presentation.
    transitionImage(
        vk::ImageLayout::eColorAttachmentOptimal,
        vk::ImageLayout::ePresentSrcKHR,
        vk::AccessFlagBits2::eColorAttachmentWrite, {},
        vk::PipelineStageFlagBits2::eColorAttachmentOutput,
        vk::PipelineStageFlagBits2::eBottomOfPipe);

    commandBuffer.end();
}
