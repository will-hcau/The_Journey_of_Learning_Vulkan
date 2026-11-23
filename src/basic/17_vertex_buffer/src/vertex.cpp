#include "vertex.hpp"

#include <cstring>
#include <stdexcept>

VertexBuffer::VertexBuffer(const Device& device, const void* data, vk::DeviceSize size)
    : _device(device),
      _buffer(createBuffer(size, vk::BufferUsageFlagBits::eVertexBuffer))
{
    // This tutorial writes directly to host-visible, host-coherent vertex memory.
    _memory = allocateMemory(_buffer, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
    _buffer.bindMemory(*_memory, 0);

    void* mapped = _memory.mapMemory(0, size);
    std::memcpy(mapped, data, static_cast<std::size_t>(size));
    _memory.unmapMemory();
}

vk::raii::Buffer VertexBuffer::createBuffer(vk::DeviceSize size, vk::BufferUsageFlags usage) const
{
    const vk::BufferCreateInfo info{.size = size, .usage = usage, .sharingMode = vk::SharingMode::eExclusive};
    return vk::raii::Buffer(_device.logicalDevice(), info);
}

vk::raii::DeviceMemory VertexBuffer::allocateMemory(
    const vk::raii::Buffer& buffer,
    vk::MemoryPropertyFlags properties) const
{
    const auto requirements = buffer.getMemoryRequirements();
    const vk::MemoryAllocateInfo info{
        .allocationSize = requirements.size,
        .memoryTypeIndex = findMemoryType(requirements.memoryTypeBits, properties)};

    return vk::raii::DeviceMemory(_device.logicalDevice(), info);
}

uint32_t VertexBuffer::findMemoryType(uint32_t typeFilter, vk::MemoryPropertyFlags properties) const
{
    const auto memoryProperties = _device.physicalDevice().getMemoryProperties();
    for (uint32_t index = 0; index < memoryProperties.memoryTypeCount; ++index)
    {
        const bool allowed = (typeFilter & (1u << index)) != 0;
        const auto available = memoryProperties.memoryTypes[index].propertyFlags;
        if (allowed && (available & properties) == properties)
            return index;
    }

    throw std::runtime_error("no compatible memory type for vertex buffer");
}
