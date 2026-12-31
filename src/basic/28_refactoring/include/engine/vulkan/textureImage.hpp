#pragma once

#include <cstdint>

#include <vulkan/vulkan_raii.hpp>

#include "device.hpp"

/** Owns an uploaded texture and the view and sampler used to read it. */
class TextureImage
{
public:
    TextureImage(const Device&, const uint8_t* rgba, uint32_t width, uint32_t height);

    const vk::raii::Image& handle() const { return _image; }
    vk::Format format() const { return _format; }

    vk::DescriptorImageInfo descriptorInfo() const;

private:
    void transition(const vk::raii::CommandBuffer&, vk::ImageLayout oldLayout,
                    vk::ImageLayout newLayout) const;
    void copyFrom(const vk::raii::CommandBuffer&, const vk::raii::Buffer&,
                  uint32_t width, uint32_t height) const;

    vk::Format _format = vk::Format::eUndefined;
    // The image must be destroyed before the memory bound to it.
    vk::raii::DeviceMemory _memory = nullptr;
    vk::raii::Image _image = nullptr;
    // Members are destroyed in reverse order: release the view before the image.
    vk::raii::ImageView _view = nullptr;
    vk::raii::Sampler _sampler = nullptr;
};
