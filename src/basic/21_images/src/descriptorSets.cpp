#include "descriptorSets.hpp"

namespace
{
constexpr uint32_t uniformBinding = 0;
}

DescriptorSets::DescriptorSets(const Device& device, uint32_t framesInFlight)
    : _device(device)
{
    // The layout describes one set: binding 0 is a uniform buffer used by the vertex shader.
    const vk::DescriptorSetLayoutBinding binding{
        .binding = uniformBinding,
        .descriptorType = vk::DescriptorType::eUniformBuffer,
        .descriptorCount = 1,
        .stageFlags = vk::ShaderStageFlagBits::eVertex};
    const vk::DescriptorSetLayoutCreateInfo layoutInfo{
        .bindingCount = 1,
        .pBindings = &binding};
    _layout = vk::raii::DescriptorSetLayout(_device.logicalDevice(), layoutInfo);

    // The pool budgets descriptors across all sets, not the storage for the matrices.
    const vk::DescriptorPoolSize poolSize{
        .type = vk::DescriptorType::eUniformBuffer,
        .descriptorCount = framesInFlight};
    const vk::DescriptorPoolCreateInfo poolInfo{
        .flags = vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet,
        .maxSets = framesInFlight,
        .poolSizeCount = 1,
        .pPoolSizes = &poolSize};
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
