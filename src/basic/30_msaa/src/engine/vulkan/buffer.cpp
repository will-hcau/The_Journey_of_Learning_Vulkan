#include "buffer.hpp"
#include "logger.hpp"

#include <cstring>
#include <stdexcept>

Buffer::Buffer(const Device& device, const void* data, vk::DeviceSize size, vk::BufferUsageFlags usage)
    : _device(device),
      _buffer(createBuffer(size, vk::BufferUsageFlagBits::eTransferDst | usage))
{
    // Host-visible staging memory is temporary; rendering reads the device-local destination.
    auto stagingBuffer = createBuffer(size, vk::BufferUsageFlagBits::eTransferSrc);
    auto stagingMemory = allocateMemory(stagingBuffer, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
    stagingBuffer.bindMemory(*stagingMemory, 0);

    void* mapped = stagingMemory.mapMemory(0, size);
    std::memcpy(mapped, data, static_cast<std::size_t>(size));
    stagingMemory.unmapMemory();

    _memory = allocateMemory(_buffer, vk::MemoryPropertyFlagBits::eDeviceLocal);
    _buffer.bindMemory(*_memory, 0);
    copyBuffer(stagingBuffer, _buffer, size);
    Logger::log(LogLevel::Verbose, "[Buffer] Uploaded ", size, " bytes");
}

Buffer::Buffer(const Device& device, vk::DeviceSize size, vk::BufferUsageFlags usage, vk::MemoryPropertyFlags properties)
    : _device(device),
      _buffer(createBuffer(size, usage))
{
    _memory = allocateMemory(_buffer, properties);
    _buffer.bindMemory(*_memory, 0);
}

void* Buffer::mapMemory(vk::DeviceSize size) const
{
    return _memory.mapMemory(0, size);
}

void Buffer::unmapMemory() const
{
    _memory.unmapMemory();
}

void Buffer::copyBuffer(const vk::raii::Buffer& source, const vk::raii::Buffer& destination, vk::DeviceSize size) const
{
    // Wait for the one-time transfer before its staging resources leave scope.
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

vk::raii::Buffer Buffer::createBuffer(vk::DeviceSize size, vk::BufferUsageFlags usage) const
{
    return vk::raii::Buffer(_device.logicalDevice(), vk::BufferCreateInfo{
        .size = size, .usage = usage, .sharingMode = vk::SharingMode::eExclusive});
}

vk::raii::DeviceMemory Buffer::allocateMemory(const vk::raii::Buffer& buffer, vk::MemoryPropertyFlags properties) const
{
    const auto requirements = buffer.getMemoryRequirements();
    return vk::raii::DeviceMemory(_device.logicalDevice(), vk::MemoryAllocateInfo{
        .allocationSize = requirements.size,
        .memoryTypeIndex = findMemoryType(requirements.memoryTypeBits, properties)});
}

uint32_t Buffer::findMemoryType(uint32_t typeFilter, vk::MemoryPropertyFlags properties) const
{
    const auto memoryProperties = _device.physicalDevice().getMemoryProperties();
    for (uint32_t index = 0; index < memoryProperties.memoryTypeCount; ++index)
    {
        const bool allowed = (typeFilter & (1u << index)) != 0;
        const auto available = memoryProperties.memoryTypes[index].propertyFlags;
        if (allowed && (available & properties) == properties)
            return index;
    }
    throw std::runtime_error("no compatible memory type for buffer");
}

VertexBuffer::VertexBuffer(const Device& device, const void* data, vk::DeviceSize size)
    : Buffer(device, data, size, vk::BufferUsageFlagBits::eVertexBuffer)
{
}

IndexBuffer::IndexBuffer(const Device& device, const uint32_t* data, std::size_t count)
    : Buffer(device, data, sizeof(uint32_t) * count, vk::BufferUsageFlagBits::eIndexBuffer),
      _indexCount(static_cast<uint32_t>(count))
{
}

UniformBuffer::UniformBuffer(const Device& device, vk::DeviceSize size)
    : Buffer(device, size, vk::BufferUsageFlagBits::eUniformBuffer,
             vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent),
      _size(size),
      _mapped(mapMemory(size))
{
}

UniformBuffer::~UniformBuffer()
{
    unmapMemory();
}

void UniformBuffer::update(const void* data) const
{
    std::memcpy(_mapped, data, static_cast<std::size_t>(_size));
}

vk::DescriptorBufferInfo UniformBuffer::descriptorInfo() const
{
    return {.buffer = *handle(), .offset = 0, .range = _size};
}

StagingBuffer::StagingBuffer(const Device& device, const void* data, vk::DeviceSize size)
    : Buffer(device, size, vk::BufferUsageFlagBits::eTransferSrc,
             vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent)
{
    void* mapped = mapMemory(size);
    std::memcpy(mapped, data, static_cast<std::size_t>(size));
    unmapMemory();
}
