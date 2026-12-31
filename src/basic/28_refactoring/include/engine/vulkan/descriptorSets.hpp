#pragma once

#include <vector>

#include <vulkan/vulkan_raii.hpp>

#include "buffer.hpp"
#include "device.hpp"

class TextureImage;

/** Owns the descriptor layout, pool, and one set per frame and material. */
class DescriptorSets
{
public:
    DescriptorSets(const Device&, vk::DescriptorSetLayout, uint32_t framesInFlight, uint32_t materialCount);

    static vk::raii::DescriptorSetLayout createLayout(const Device&);

    const vk::raii::DescriptorSet& set(uint32_t frameIndex, uint32_t materialIndex) const { return _sets.at(frameIndex * _materialCount + materialIndex); }

    void writeUniformBuffer(uint32_t frameIndex, uint32_t materialIndex, const UniformBuffer&) const;
    void writeTexture(uint32_t frameIndex, uint32_t materialIndex, const TextureImage&) const;

private:
    const Device& _device;
    uint32_t _materialCount;

    vk::raii::DescriptorPool _pool = nullptr;
    std::vector<vk::raii::DescriptorSet> _sets;
};
