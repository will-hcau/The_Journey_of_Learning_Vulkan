#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <vector>

#include <glm/ext/matrix_clip_space.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "commandBuffer.hpp"
#include "descriptorSets.hpp"
#include "device.hpp"
#include "depthBuffer.hpp"
#include "graphicsPipeline.hpp"
#include "textureImage.hpp"
#include "log.h"
#include "swapchain.hpp"
#include "vulkan_config.hpp"
#include "vulkan_instance.hpp"
#include "window.hpp"
#include "buffer.hpp"
#include "modelLoader.hpp"

class LoadingModelsExample
{
public:
    void setup(const std::filesystem::path& directory)
    {
        _shaderDirectory = directory;
        _window = std::make_unique<Window>(vulkan_config::windowWidth, vulkan_config::windowHeight, vulkan_config::applicationName);
        _instance = std::make_unique<VulkanInstance>();
        _surface = std::make_unique<vk::raii::SurfaceKHR>(_instance->createSurface(*_window));
        _device = std::make_unique<Device>(*_instance, *_surface);

        const ModelLoader loader(directory / "lowpoly_city" / "scene.gltf");
        const auto model = loader.load();
        _instances = model.instances;

        // Fit the camera to the transformed scene, including parent node transforms.
        glm::vec3 minimum(std::numeric_limits<float>::max());
        glm::vec3 maximum(std::numeric_limits<float>::lowest());
        for (const auto& draw : _instances)
        {
            for (uint32_t i = 0; i < draw.indexCount; ++i)
            {
                const auto& vertex = model.vertices[model.indices[draw.firstIndex + i]];
                const glm::vec3 position(draw.worldTransform * glm::vec4(vertex.position, 1.0F));
                minimum = glm::min(minimum, position);
                maximum = glm::max(maximum, position);
            }
        }
        _sceneCenter = (minimum + maximum) * 0.5F;
        _sceneRadius = std::max(glm::length(maximum - minimum) * 0.5F, 0.01F);
    
        for (const auto& material : model.materials)
            _textures.push_back(std::make_unique<TextureImage>(*_device, material.rgba.data(), material.width, material.height));

        _swapchain = std::make_unique<Swapchain>(*_device, *_surface, *_window);

        createDepthBuffers();

        _descriptorSets = std::make_unique<DescriptorSets>(*_device, framesInFlight, static_cast<uint32_t>(_textures.size()));
        for (uint32_t frame = 0; frame < framesInFlight; ++frame)
        {
            _uniformBuffers[frame] = std::make_unique<UniformBuffer>(*_device, sizeof(UniformBufferObject));
            // Each material shares this frame's matrices and has its own texture.
            for (uint32_t material = 0; material < _textures.size(); ++material)
            {
                _descriptorSets->writeUniformBuffer(frame, material, *_uniformBuffers[frame]);
                _descriptorSets->writeTexture(frame, material, *_textures[material]);
            }
        }

        _pipeline = std::make_unique<GraphicsPipeline>(*_device, *_swapchain, directory, *_descriptorSets->layout(), _depthBuffers[0]->format());
        // GPU buffers own the data after staging completes.
        _vertexBuffer = std::make_unique<VertexBuffer>(
            *_device, model.vertices.data(), model.vertices.size() * sizeof(ModelVertex));
        _indexBuffer = std::make_unique<IndexBuffer>(*_device, model.indices.data(), model.indices.size());
        _commandBuffers = std::make_unique<CommandBuffer>(*_device, framesInFlight);

        // Keep synchronization per CPU frame slot, as in the tutorial.
        for (uint32_t frame = 0; frame < framesInFlight; ++frame)
        {
            _imageAvailable.push_back(vk::raii::Semaphore(_device->logicalDevice(), vk::SemaphoreCreateInfo{}));
            _frameFences.push_back(vk::raii::Fence(
                _device->logicalDevice(),
                vk::FenceCreateInfo{.flags = vk::FenceCreateFlagBits::eSignaled}));
        }

        createSwapchainSynchronization();
    }

    void run()
    {
        while (!_window->shouldClose())
        {
            _window->pollEvents();
            drawFrame();
        }

        _device->logicalDevice().waitIdle();
    }

private:
    // Two frame slots allow CPU submission to overlap work already queued on the GPU.
    static constexpr uint32_t framesInFlight = 2;

    struct UniformBufferObject
    {
        alignas(16) glm::mat4 model;
        alignas(16) glm::mat4 view;
        alignas(16) glm::mat4 proj;
    };

    void updateUniformBuffer(uint32_t frameIndex)
    {
        static const auto start = std::chrono::steady_clock::now();
        const float seconds = std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();
        const auto extent = _swapchain->extent();
        const float aspectRatio = static_cast<float>(extent.width) / static_cast<float>(extent.height);

        // Orbit the scene without changing the individual node transforms.
        const float angle = seconds * glm::radians(10.0F);
        const float distance = _sceneRadius * 1.5F * std::max(1.0F, 1.0F / aspectRatio);
        const float elevation = glm::radians(18.0F);
        const glm::vec3 eye = _sceneCenter + distance * glm::vec3(std::cos(angle), std::sin(angle), std::tan(elevation));
        const UniformBufferObject ubo{
            .model = glm::mat4(1.0F),
            .view = glm::lookAtRH(eye, _sceneCenter, glm::vec3(0.0F, 0.0F, 1.0F)),
            .proj = glm::perspectiveRH_ZO(glm::radians(45.0F), aspectRatio, _sceneRadius * 0.01F, distance + _sceneRadius * 4.0F)};
        _uniformBuffers[frameIndex]->update(&ubo);
    }

    void drawFrame()
    {
        auto& frameFence = _frameFences[_currentFrame];

        // Do not reuse this frame slot until its previous GPU work is complete.
        if (_device->logicalDevice().waitForFences(*frameFence, vk::True, UINT64_MAX) != vk::Result::eSuccess)
            throw std::runtime_error("failed to wait for frame fence");

        auto [acquireResult, imageIndex] = _swapchain->handle().acquireNextImage(
            UINT64_MAX, *_imageAvailable[_currentFrame], nullptr);
        if (acquireResult == vk::Result::eErrorOutOfDateKHR)
        {
            // No image was acquired, so skip submission and rebuild before the next frame.
            // The frame fence is still signaled because it is reset only before submission.
            recreateSwapchain();
            return;
        }
        // A suboptimal chain can still render this frame; refresh it after presentation.
        if (acquireResult != vk::Result::eSuccess && acquireResult != vk::Result::eSuboptimalKHR)
            throw std::runtime_error("failed to acquire a swap-chain image");

        // A swap-chain image may still be used by a different frame slot.
        // Wait for that submission before recording into and reusing its image.
        if (_imagesInFlight[imageIndex] &&
            _device->logicalDevice().waitForFences(_imagesInFlight[imageIndex], vk::True, UINT64_MAX) != vk::Result::eSuccess)
            throw std::runtime_error("failed to wait for swap-chain image fence");
        _imagesInFlight[imageIndex] = *frameFence;

        // The frame fence has completed, so the GPU is done reading this slot's matrices.
        updateUniformBuffer(_currentFrame);
        _commandBuffers->record(
            _currentFrame, imageIndex, *_swapchain, *_pipeline, *_vertexBuffer, *_indexBuffer,
            *_descriptorSets, *_depthBuffers[_currentFrame], _instances);

        // Reset only after acquisition succeeds; otherwise an early return
        // could leave the fence unsignaled and deadlock the next frame.
        _device->logicalDevice().resetFences(*frameFence);

        const vk::PipelineStageFlags waitStage = vk::PipelineStageFlagBits::eColorAttachmentOutput;
        const auto& commandBuffer = _commandBuffers->buffer(_currentFrame);
        auto& renderFinished = _renderFinished[imageIndex];
        const vk::SubmitInfo submitInfo{
            .waitSemaphoreCount = 1,
            .pWaitSemaphores = &*_imageAvailable[_currentFrame],
            .pWaitDstStageMask = &waitStage,
            .commandBufferCount = 1,
            .pCommandBuffers = &*commandBuffer,
            .signalSemaphoreCount = 1,
            .pSignalSemaphores = &*renderFinished};

        _device->graphicsQueue().submit(submitInfo, *frameFence);

        const vk::PresentInfoKHR presentInfo{
            .waitSemaphoreCount = 1,
            .pWaitSemaphores = &*renderFinished,
            .swapchainCount = 1,
            .pSwapchains = &*_swapchain->handle(),
            .pImageIndices = &imageIndex};

        const auto presentResult = _device->graphicsQueue().presentKHR(presentInfo);
        if (presentResult != vk::Result::eSuccess &&
            presentResult != vk::Result::eSuboptimalKHR &&
            presentResult != vk::Result::eErrorOutOfDateKHR)
            throw std::runtime_error("failed to present a swap-chain image");

        if (acquireResult == vk::Result::eSuboptimalKHR ||
            presentResult == vk::Result::eSuboptimalKHR ||
            presentResult == vk::Result::eErrorOutOfDateKHR ||
            _window->framebufferResized())
            recreateSwapchain();

        // Advance the independent CPU frame slot, not the acquired image index.
        _currentFrame = (_currentFrame + 1) % framesInFlight;
    }

    void createDepthBuffers()
    {
        // Each frame fence protects its own depth image from concurrent reuse.
        for (auto& depth : _depthBuffers)
            depth = std::make_unique<DepthBuffer>(*_device, _swapchain->extent());
    }

    void createSwapchainSynchronization()
    {
        // These semaphores and fence slots are indexed by swapchain image, whose count can change.
        _renderFinished.clear();
        _renderFinished.reserve(_swapchain->images().size());

        for (std::size_t image = 0; image < _swapchain->images().size(); ++image)
            _renderFinished.emplace_back(_device->logicalDevice(), vk::SemaphoreCreateInfo{});

        _imagesInFlight.assign(_swapchain->images().size(), vk::Fence{});
    }

    void recreateSwapchain()
    {
        // Finish queued work before releasing anything that its commands may reference.
        _device->logicalDevice().waitIdle();

        // The pipeline was built for the old swapchain format. Recorded commands
        // contain the old image views and extent, so discard both before rebuilding.
        _commandBuffers->reset();
        _pipeline.reset();
        for (auto& depth : _depthBuffers)
            depth.reset();

        // This also waits out minimization, then rebuilds the swapchain and image views.
        _swapchain->recreate();
        if (_window->shouldClose())
            return;

        // Depth images must match the new framebuffer extent.
        createDepthBuffers();
        // Match the pipeline and per-image synchronization state to the new chain.
        _pipeline = std::make_unique<GraphicsPipeline>(*_device, *_swapchain, _shaderDirectory, *_descriptorSets->layout(), _depthBuffers[0]->format());
        createSwapchainSynchronization();
        _window->clearFramebufferResized();
    }

    std::unique_ptr<Window> _window;
    std::unique_ptr<VulkanInstance> _instance;
    std::unique_ptr<vk::raii::SurfaceKHR> _surface;
    std::unique_ptr<Device> _device;
    std::vector<std::unique_ptr<TextureImage>> _textures;
    glm::vec3 _sceneCenter{0.0F};
    float _sceneRadius = 1.0F;
    std::unique_ptr<Swapchain> _swapchain;
    std::array<std::unique_ptr<UniformBuffer>, framesInFlight> _uniformBuffers;
    std::array<std::unique_ptr<DepthBuffer>, framesInFlight> _depthBuffers;
    std::unique_ptr<DescriptorSets> _descriptorSets;
    std::unique_ptr<GraphicsPipeline> _pipeline;
    std::unique_ptr<VertexBuffer> _vertexBuffer;
    std::unique_ptr<IndexBuffer> _indexBuffer;
    std::vector<MeshInstance> _instances;
    std::unique_ptr<CommandBuffer> _commandBuffers;

    std::vector<vk::raii::Semaphore> _imageAvailable;
    std::vector<vk::raii::Semaphore> _renderFinished;
    std::vector<vk::raii::Fence> _frameFences;
    std::vector<vk::Fence> _imagesInFlight;
    uint32_t _currentFrame = 0;
    std::filesystem::path _shaderDirectory;
};

int main(int argc, char** argv)
{
    try
    {
        const auto executable = std::filesystem::absolute(
            argc > 0 ? std::filesystem::path(argv[0]) : std::filesystem::current_path());

        LoadingModelsExample app;
        app.setup(executable.parent_path());
        app.run();
    }
    catch (const std::exception& exception)
    {
        LOG_ERROR(exception.what());
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
