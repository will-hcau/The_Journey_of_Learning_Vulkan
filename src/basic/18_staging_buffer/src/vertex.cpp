#include "vertex.hpp"

#include <cstring>
#include <stdexcept>

VertexBuffer::VertexBuffer(const Device& device, const void* data, vk::DeviceSize size)
    : _device(device),
      _buffer(createBuffer(size, vk::BufferUsageFlagBits::eTransferDst | vk::BufferUsageFlagBits::eVertexBuffer))
{
    // Keep a temporary CPU-writable buffer for the upload, then render from fast device-local memory.
    auto stagingBuffer = createBuffer(size, vk::BufferUsageFlagBits::eTransferSrc);
    auto stagingMemory = allocateMemory(stagingBuffer, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
    stagingBuffer.bindMemory(*stagingMemory, 0);

    void* mapped = stagingMemory.mapMemory(0, size);
    std::memcpy(mapped, data, static_cast<std::size_t>(size));
    stagingMemory.unmapMemory();

    _memory = allocateMemory(_buffer, vk::MemoryPropertyFlagBits::eDeviceLocal);
    _buffer.bindMemory(*_memory, 0);
    copyBuffer(stagingBuffer, _buffer, size);
}

void VertexBuffer::copyBuffer(const vk::raii::Buffer& source, const vk::raii::Buffer& destination, vk::DeviceSize size) const
{
    // Submit the one-time transfer and wait before temporary staging resources leave scope.
    const vk::CommandPoolCreateInfo poolInfo{
        .flags = vk::CommandPoolCreateFlagBits::eTransient,
        .queueFamilyIndex = *_device.queueFamilies().graphicsAndPresent};
    vk::raii::CommandPool pool(_device.logicalDevice(), poolInfo);

    const vk::CommandBufferAllocateInfo allocationInfo{
        .commandPool = *pool,
        .level = vk::CommandBufferLevel::ePrimary,
        .commandBufferCount = 1};
    auto commandBuffers = vk::raii::CommandBuffers(_device.logicalDevice(), allocationInfo);
    const auto& commandBuffer = commandBuffers.front();
    commandBuffer.begin({.flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit});
    commandBuffer.copyBuffer(*source, *destination, vk::BufferCopy{.size = size});
    commandBuffer.end();

    const vk::SubmitInfo submitInfo{
        .commandBufferCount = 1,
        .pCommandBuffers = &*commandBuffer};
    _device.graphicsQueue().submit(submitInfo, nullptr);
    _device.graphicsQueue().waitIdle();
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
