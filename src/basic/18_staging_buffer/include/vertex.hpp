#pragma once

#include <cstddef>
#include <vulkan/vulkan_raii.hpp>

#include "device.hpp"

/** Uploads vertices through host-visible staging memory into device-local memory. */
class VertexBuffer
{
public:
    VertexBuffer(const Device&, const void* data, vk::DeviceSize size);

    const vk::raii::Buffer& handle() const { return _buffer; }

private:
    const Device& _device;
    vk::raii::DeviceMemory _memory = nullptr;
    vk::raii::Buffer _buffer = nullptr;

    uint32_t findMemoryType(uint32_t typeFilter, vk::MemoryPropertyFlags properties) const;
    vk::raii::Buffer createBuffer(vk::DeviceSize, vk::BufferUsageFlags) const;
    vk::raii::DeviceMemory allocateMemory(const vk::raii::Buffer&, vk::MemoryPropertyFlags) const;
    void copyBuffer(const vk::raii::Buffer& source, const vk::raii::Buffer& destination, vk::DeviceSize size) const;
};
