#pragma once

#include <vector>

#include <vulkan/vulkan_raii.hpp>

#include "buffer.hpp"
#include "device.hpp"

class TextureImage;

/** Owns the descriptor layout, pool, and one set per frame slot. */
class DescriptorSets
{
public:
    DescriptorSets(const Device&, uint32_t framesInFlight);

    const vk::raii::DescriptorSetLayout& layout() const { return _layout; }
    const vk::raii::DescriptorSet& set(uint32_t frameIndex) const { return _sets.at(frameIndex); }
    void writeUniformBuffer(uint32_t frameIndex, const UniformBuffer&) const;
    void writeTexture(uint32_t frameIndex, const TextureImage&) const;

private:
    const Device& _device;
    vk::raii::DescriptorSetLayout _layout = nullptr;
    vk::raii::DescriptorPool _pool = nullptr;
    std::vector<vk::raii::DescriptorSet> _sets;
};
