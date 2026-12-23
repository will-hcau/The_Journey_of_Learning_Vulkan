#include "descriptorSets.hpp"

#include <array>

#include "textureImage.hpp"

namespace
{
constexpr uint32_t uniformBinding = 0;
constexpr uint32_t textureBinding = 1;
}

DescriptorSets::DescriptorSets(const Device& device, uint32_t framesInFlight)
    : _device(device)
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

    // Each frame set needs one descriptor of each type, even when sharing a texture.
    const std::array<vk::DescriptorPoolSize, 2> poolSizes{{
        {.type = vk::DescriptorType::eUniformBuffer, .descriptorCount = framesInFlight},
        {.type = vk::DescriptorType::eCombinedImageSampler, .descriptorCount = framesInFlight}}};

    const vk::DescriptorPoolCreateInfo poolInfo{
        .flags = vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet,
        .maxSets = framesInFlight,
        .poolSizeCount = static_cast<uint32_t>(poolSizes.size()),
        .pPoolSizes = poolSizes.data()};
    _pool = vk::raii::DescriptorPool(_device.logicalDevice(), poolInfo);

    // Allocate one set per frame slot, all using the same layout.
    const std::vector<vk::DescriptorSetLayout> layouts(framesInFlight, *_layout);
    const vk::DescriptorSetAllocateInfo allocateInfo{
        .descriptorPool = *_pool,
        .descriptorSetCount = framesInFlight,
        .pSetLayouts = layouts.data()};
    _sets = vk::raii::DescriptorSets(_device.logicalDevice(), allocateInfo);
}

void DescriptorSets::writeUniformBuffer(uint32_t frameIndex, const UniformBuffer& buffer) const
{
    const auto bufferInfo = buffer.descriptorInfo();
    const vk::WriteDescriptorSet write{
        .dstSet = *set(frameIndex),
        .dstBinding = uniformBinding,
        .descriptorCount = 1,
        .descriptorType = vk::DescriptorType::eUniformBuffer,
        .pBufferInfo = &bufferInfo};
    _device.logicalDevice().updateDescriptorSets(write, {});
}

void DescriptorSets::writeTexture(uint32_t frameIndex, const TextureImage& texture) const
{
    const auto imageInfo = texture.descriptorInfo();
    const vk::WriteDescriptorSet write{
        .dstSet = *set(frameIndex),
        .dstBinding = textureBinding,
        .descriptorCount = 1,
        .descriptorType = vk::DescriptorType::eCombinedImageSampler,
        .pImageInfo = &imageInfo};
    _device.logicalDevice().updateDescriptorSets(write, {});
}
