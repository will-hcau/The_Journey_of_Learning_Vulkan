#include "descriptorSets.hpp"

#include <array>

#include "textureImage.hpp"

namespace
{
constexpr uint32_t uniformBinding = 0;
constexpr uint32_t textureBinding = 1;
}

DescriptorSets::DescriptorSets(const Device& device, uint32_t framesInFlight, uint32_t materialCount)
    : _device(device), _materialCount(materialCount)
{
    // Match set 0 in the shader: the vertex stage reads matrices, the fragment stage samples the texture.
    const std::array<vk::DescriptorSetLayoutBinding, 2> bindings{{
        {.binding = uniformBinding,
         .descriptorType = vk::DescriptorType::eUniformBuffer,
         .descriptorCount = 1,
         .stageFlags = vk::ShaderStageFlagBits::eVertex},
        {.binding = textureBinding,
         .descriptorType = vk::DescriptorType::eCombinedImageSampler,
         .descriptorCount = 1,
         .stageFlags = vk::ShaderStageFlagBits::eFragment}}};

    const vk::DescriptorSetLayoutCreateInfo layoutInfo{
        .bindingCount = static_cast<uint32_t>(bindings.size()),
        .pBindings = bindings.data()};
    _layout = vk::raii::DescriptorSetLayout(_device.logicalDevice(), layoutInfo);

    // Each frame and material pair needs a set with a buffer and a texture.
    const uint32_t setCount = framesInFlight * materialCount;
    const std::array<vk::DescriptorPoolSize, 2> poolSizes{{
        {.type = vk::DescriptorType::eUniformBuffer, .descriptorCount = setCount},
        {.type = vk::DescriptorType::eCombinedImageSampler, .descriptorCount = setCount}}};

    const vk::DescriptorPoolCreateInfo poolInfo{
        .flags = vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet,
        .maxSets = setCount,
        .poolSizeCount = static_cast<uint32_t>(poolSizes.size()),
        .pPoolSizes = poolSizes.data()};
    _pool = vk::raii::DescriptorPool(_device.logicalDevice(), poolInfo);

    // Allocate one set per frame and material pair, all using the same layout.
    const std::vector<vk::DescriptorSetLayout> layouts(setCount, *_layout);
    const vk::DescriptorSetAllocateInfo allocateInfo{
        .descriptorPool = *_pool,
        .descriptorSetCount = setCount,
        .pSetLayouts = layouts.data()};
    _sets = vk::raii::DescriptorSets(_device.logicalDevice(), allocateInfo);
}

void DescriptorSets::writeUniformBuffer(uint32_t frameIndex, uint32_t materialIndex, const UniformBuffer& buffer) const
{
    const auto bufferInfo = buffer.descriptorInfo();
    const vk::WriteDescriptorSet write{
        .dstSet = *set(frameIndex, materialIndex),
        .dstBinding = uniformBinding,
        .descriptorCount = 1,
        .descriptorType = vk::DescriptorType::eUniformBuffer,
        .pBufferInfo = &bufferInfo};
    _device.logicalDevice().updateDescriptorSets(write, {});
}

void DescriptorSets::writeTexture(uint32_t frameIndex, uint32_t materialIndex, const TextureImage& texture) const
{
    const auto imageInfo = texture.descriptorInfo();
    const vk::WriteDescriptorSet write{
        .dstSet = *set(frameIndex, materialIndex),
        .dstBinding = textureBinding,
        .descriptorCount = 1,
        .descriptorType = vk::DescriptorType::eCombinedImageSampler,
        .pImageInfo = &imageInfo};
    _device.logicalDevice().updateDescriptorSets(write, {});
}
