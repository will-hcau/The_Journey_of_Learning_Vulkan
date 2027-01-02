#pragma once

#include <vector>

#include <vulkan/vulkan_raii.hpp>

#include "device.hpp"
#include "depthBuffer.hpp"
#include "colorBuffer.hpp"
#include "graphicsPipeline.hpp"
#include "swapchain.hpp"
#include "buffer.hpp"
#include "modelLoader.hpp"

class DescriptorSets;

struct DrawCommand
{
    const VertexBuffer* vertices;
    const IndexBuffer* indices;
    const DescriptorSets* descriptors;
    glm::mat4 worldTransform;
    uint32_t firstIndex;
    uint32_t indexCount;
    uint32_t materialIndex;
};

/** Owns a resettable command pool and one primary command buffer per frame slot. */
class CommandBuffer
{
public:
    explicit CommandBuffer(const Device&, uint32_t framesInFlight);

    /** Record a render pass that draws to the acquired swap-chain image. */
    void record(uint32_t frameIndex, uint32_t imageIndex, const Swapchain&, const GraphicsPipeline&,
                const ColorBuffer*, const DepthBuffer&, const std::vector<DrawCommand>&);
    void reset();

    const vk::raii::CommandBuffer& buffer(uint32_t frameIndex) const;

private:
    const Device& _device;
    vk::raii::CommandPool _pool = nullptr;
    std::vector<vk::raii::CommandBuffer> _buffers;
};
