#pragma once

#include <cstddef>

#include <vulkan/vulkan_raii.hpp>

#include "device.hpp"

/** Owns a buffer and its memory; static geometry is uploaded through staging memory. */
class Buffer
{
public:
    Buffer(const Device&, const void* data, vk::DeviceSize size, vk::BufferUsageFlags usage);
    virtual ~Buffer() = default;

    const vk::raii::Buffer& handle() const { return _buffer; }

protected:
    Buffer(const Device&, vk::DeviceSize size, vk::BufferUsageFlags usage, vk::MemoryPropertyFlags properties);
    void* mapMemory(vk::DeviceSize size) const;
    void unmapMemory() const;

    const Device& _device;

private:
    vk::raii::DeviceMemory _memory = nullptr;
    vk::raii::Buffer _buffer = nullptr;

    uint32_t findMemoryType(uint32_t typeFilter, vk::MemoryPropertyFlags properties) const;
    vk::raii::Buffer createBuffer(vk::DeviceSize, vk::BufferUsageFlags) const;
    vk::raii::DeviceMemory allocateMemory(const vk::raii::Buffer&, vk::MemoryPropertyFlags) const;
    void copyBuffer(const vk::raii::Buffer& source, const vk::raii::Buffer& destination, vk::DeviceSize size) const;
};

/** Vertex data wrapper that chooses the vertex-buffer usage flag. */
class VertexBuffer : public Buffer
{
public:
    VertexBuffer(const Device&, const void* data, vk::DeviceSize size);
};

/** 16-bit index data wrapper; retains the count needed by drawIndexed. */
class IndexBuffer : public Buffer
{
public:
    IndexBuffer(const Device&, const uint16_t* data, std::size_t count);

    uint32_t indexCount() const { return _indexCount; }

private:
    uint32_t _indexCount;
};

/** Host-visible uniform data that stays mapped for frequent CPU updates. */
class UniformBuffer : public Buffer
{
public:
    UniformBuffer(const Device&, vk::DeviceSize size);
    ~UniformBuffer() override;

    /** Copy exactly the number of bytes specified when the buffer was created. */
    void update(const void* data) const;
    vk::DescriptorBufferInfo descriptorInfo() const;

private:
    vk::DeviceSize _size;
    void* _mapped;
};

/** Temporary host-visible source for uploads to GPU resources. */
class StagingBuffer : public Buffer
{
public:
    StagingBuffer(const Device&, const void* data, vk::DeviceSize size);
};
