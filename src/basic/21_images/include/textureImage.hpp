#pragma once

#include <filesystem>

#include <vulkan/vulkan_raii.hpp>

#include "device.hpp"

/** Owns a device-local image uploaded from an image file. */
class TextureImage
{
public:
    TextureImage(const Device&, const std::filesystem::path&);

    const vk::raii::Image& handle() const { return _image; }
    vk::Format format() const { return _format; }

private:
    void transition(const vk::raii::CommandBuffer&, vk::ImageLayout oldLayout,
                    vk::ImageLayout newLayout) const;
    void copyFrom(const vk::raii::CommandBuffer&, const vk::raii::Buffer&,
                  uint32_t width, uint32_t height) const;

    vk::Format _format = vk::Format::eUndefined;
    // The image must be destroyed before the memory bound to it.
    vk::raii::DeviceMemory _memory = nullptr;
    vk::raii::Image _image = nullptr;
};
