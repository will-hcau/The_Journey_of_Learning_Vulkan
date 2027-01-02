#pragma once

#include <filesystem>
#include <memory>
#include <vector>

#include "camera.hpp"
#include "commandBuffer.hpp"
#include "descriptorSets.hpp"
#include "frameResources.hpp"
#include "resourceManager.hpp"
#include "vulkanContext.hpp"

class Renderer
{
public:
    Renderer(const VulkanContext&, Window&, const std::filesystem::path& shaderDirectory);
    ~Renderer();

    ModelHandle loadModel(const std::filesystem::path&);
    SceneBounds modelBounds(ModelHandle) const;

    float aspectRatio() const;

    void render(const Scene&, const Camera&);

private:
    bool acquireFrame(uint32_t& imageIndex);
    void recordFrame(uint32_t imageIndex, const Scene&, const Camera&);
    void submitFrame(uint32_t imageIndex);
    void presentFrame(uint32_t imageIndex);

    void createSwapchainResources();
    void recreateSwapchain();

    const VulkanContext& _context;
    Window& _window;
    std::filesystem::path _shaderDirectory;

    Swapchain _swapchain;
    std::vector<std::unique_ptr<FrameResources>> _frames;

    vk::raii::DescriptorSetLayout _descriptorLayout;
    ResourceManager _resources;
    CommandBuffer _commands;

    std::vector<std::unique_ptr<DepthBuffer>> _depthBuffers;
    std::vector<std::unique_ptr<ColorBuffer>> _colorBuffers;
    std::unique_ptr<GraphicsPipeline> _pipeline;

    std::vector<vk::raii::Semaphore> _renderFinished;
    std::vector<vk::Fence> _imagesInFlight;

    uint32_t _currentFrame = 0;
    bool _recreateAfterPresent = false;
};
