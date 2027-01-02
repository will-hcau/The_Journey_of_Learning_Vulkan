#include "renderer.hpp"

#include <stdexcept>

#include "engineConfig.hpp"
#include "logger.hpp"

Renderer::Renderer(const VulkanContext& context, Window& window, const std::filesystem::path& shaderDirectory)
    : _context(context), _window(window), _shaderDirectory(shaderDirectory),
      _swapchain(context.device(), context.surface(), window),
      _descriptorLayout(DescriptorSets::createLayout(context.device())),
      _resources(context.device(), *_descriptorLayout, _frames),
      _commands(context.device(), engineConfig::kFramesInFlight)
{
    // Each frame slot has its own uniforms and fence. The resource manager keeps
    // a reference to this vector and uses it when creating model descriptors.
    for (uint32_t i = 0; i < engineConfig::kFramesInFlight; ++i)
        _frames.push_back(std::make_unique<FrameResources>(_context.device()));

    createSwapchainResources();
}

Renderer::~Renderer()
{
    // All dependent GPU resources must outlive submitted work.
    _context.device().logicalDevice().waitIdle();
}

ModelHandle Renderer::loadModel(const std::filesystem::path& path)
{
    return _resources.loadModel(path);
}

SceneBounds Renderer::modelBounds(ModelHandle handle) const
{
    return _resources.model(handle).bounds();
}

float Renderer::aspectRatio() const
{
    const auto extent = _swapchain.extent();
    return static_cast<float>(extent.width) / static_cast<float>(extent.height);
}

void Renderer::render(const Scene& scene, const Camera& camera)
{
    // An out-of-date swapchain can skip this frame without submitting work.
    uint32_t imageIndex = 0;
    if (!acquireFrame(imageIndex))
        return;

    recordFrame(imageIndex, scene, camera);
    submitFrame(imageIndex);
    presentFrame(imageIndex);

    _currentFrame = (_currentFrame + 1) % engineConfig::kFramesInFlight;
}

bool Renderer::acquireFrame(uint32_t& imageIndex)
{
    const auto& device = _context.device().logicalDevice();
    const auto& frame = *_frames[_currentFrame];

    // Wait before reusing this slot's command buffer, uniforms and depth image.
    if (device.waitForFences(*frame.fence(), vk::True, UINT64_MAX) != vk::Result::eSuccess)
        throw std::runtime_error("failed to wait for frame fence");

    // Acquisition signals the slot's image-available semaphore when the image is ready.
    const auto [result, index] = _swapchain.handle().acquireNextImage(UINT64_MAX, *frame.imageAvailable(), nullptr);
    if (result == vk::Result::eErrorOutOfDateKHR)
    {
        recreateSwapchain();
        return false;
    }
    if (result != vk::Result::eSuccess && result != vk::Result::eSuboptimalKHR)
        throw std::runtime_error("failed to acquire swapchain image");

    imageIndex = index;
    _recreateAfterPresent = result == vk::Result::eSuboptimalKHR;

    // Swapchain images and CPU frame slots have different lifetimes. An image
    // may still be associated with work submitted by another slot.
    if (_imagesInFlight[imageIndex] &&
        device.waitForFences(_imagesInFlight[imageIndex], vk::True, UINT64_MAX) != vk::Result::eSuccess)
        throw std::runtime_error("failed to wait for image fence");

    _imagesInFlight[imageIndex] = *frame.fence();
    return true;
}

void Renderer::recordFrame(uint32_t imageIndex, const Scene& scene, const Camera& camera)
{
    // The current slot is no longer in use by the GPU, so its uniform data can be updated.
    const auto matrices = calculateCameraMatrices(camera, aspectRatio());
    _frames[_currentFrame]->uniforms().update(&matrices);

    // Resolve scene handles into GPU resources only for recording. Scene objects
    // remain independent of Vulkan handles.
    std::vector<DrawCommand> draws;
    for (const auto& object : scene.objects())
        _resources.model(object.model).appendDraws(draws, object.transform);

    const auto* colorBuffer = _colorBuffers.empty() ? nullptr : _colorBuffers[_currentFrame].get();
    _commands.record(_currentFrame, imageIndex, _swapchain, *_pipeline, colorBuffer,
                     *_depthBuffers[_currentFrame], draws);
}

void Renderer::submitFrame(uint32_t imageIndex)
{
    const auto& device = _context.device().logicalDevice();
    const auto& frame = *_frames[_currentFrame];
    const auto& command = _commands.buffer(_currentFrame);
    const vk::PipelineStageFlags waitStage = vk::PipelineStageFlagBits::eColorAttachmentOutput;
    const vk::SubmitInfo info{
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &*frame.imageAvailable(),
        .pWaitDstStageMask = &waitStage,
        .commandBufferCount = 1,
        .pCommandBuffers = &*command,
        .signalSemaphoreCount = 1,
        .pSignalSemaphores = &*_renderFinished[imageIndex]};

    // Reset only after acquisition and recording succeed. An early return after
    // resetting would leave the fence unsignaled with no submission to signal it.
    device.resetFences(*frame.fence());

    _context.device().graphicsQueue().submit(info, *frame.fence());
}

void Renderer::presentFrame(uint32_t imageIndex)
{
    // Presentation waits for the semaphore belonging to the acquired image.
    const vk::PresentInfoKHR info{
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &*_renderFinished[imageIndex],
        .swapchainCount = 1,
        .pSwapchains = &*_swapchain.handle(),
        .pImageIndices = &imageIndex};
    const auto result = _context.device().graphicsQueue().presentKHR(info);
    if (result != vk::Result::eSuccess && result != vk::Result::eSuboptimalKHR &&
        result != vk::Result::eErrorOutOfDateKHR)
        throw std::runtime_error("failed to present swapchain image");

    if (_recreateAfterPresent || result != vk::Result::eSuccess || _window.framebufferResized())
        recreateSwapchain();
}

void Renderer::createSwapchainResources()
{
    for (uint32_t i = 0; i < engineConfig::kFramesInFlight; ++i)
    {
        _depthBuffers.push_back(std::make_unique<DepthBuffer>(
            _context.device(), _swapchain.extent(), _context.device().sampleCount()));
        if (_context.device().sampleCount() != vk::SampleCountFlagBits::e1)
        {
            _colorBuffers.push_back(std::make_unique<ColorBuffer>(
                _context.device(), _swapchain.imageFormat(), _swapchain.extent(), _context.device().sampleCount()));
        }
    }

    _pipeline = std::make_unique<GraphicsPipeline>(
        _context.device(), _swapchain, _shaderDirectory, *_descriptorLayout,
        _depthBuffers.front()->format(), _context.device().sampleCount());

    // Presentation semaphores follow swapchain images, whose count can change on resize.
    for (std::size_t i = 0; i < _swapchain.images().size(); ++i)
        _renderFinished.emplace_back(_context.device().logicalDevice(), vk::SemaphoreCreateInfo{});

    _imagesInFlight.assign(_swapchain.images().size(), vk::Fence{});
}

void Renderer::recreateSwapchain()
{
    Logger::log(LogLevel::Debug, "[Renderer] Recreating swapchain");
    // Finish GPU work and discard recorded references before replacing attachments.
    _context.device().logicalDevice().waitIdle();
    _commands.reset();
    _pipeline.reset();
    _depthBuffers.clear();
    _colorBuffers.clear();
    _renderFinished.clear();
    _imagesInFlight.clear();

    _swapchain.recreate();
    if (_window.shouldClose())
        return;

    createSwapchainResources();
    _window.clearFramebufferResized();
}
