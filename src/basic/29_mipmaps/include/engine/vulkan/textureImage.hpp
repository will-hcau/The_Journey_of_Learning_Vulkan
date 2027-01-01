#pragma once

#include <cstdint>

#include <vulkan/vulkan_raii.hpp>

#include "device.hpp"

/** Owns an uploaded texture, its mip chain, view and sampler. */
class TextureImage
{
public:
    TextureImage(const Device&, const uint8_t* rgba, uint32_t width, uint32_t height);

    const vk::raii::Image& handle() const { return _image; }
    vk::Format format() const { return _format; }
    uint32_t mipLevels() const { return _mipLevels; }

    vk::DescriptorImageInfo descriptorInfo() const;

private:
    void transition(const vk::raii::CommandBuffer&, uint32_t baseLevel, uint32_t levelCount,
                    vk::ImageLayout oldLayout, vk::ImageLayout newLayout) const;
    void copyFrom(const vk::raii::CommandBuffer&, const vk::raii::Buffer&,
                  uint32_t width, uint32_t height) const;
    void generateMipmaps(const vk::raii::CommandBuffer&, uint32_t width, uint32_t height) const;
    void blitLevel(const vk::raii::CommandBuffer&, uint32_t level,
                   uint32_t width, uint32_t height, uint32_t nextWidth, uint32_t nextHeight) const;

    vk::Format _format = vk::Format::eR8G8B8A8Srgb;
    uint32_t _mipLevels = 1;

    // Release the sampler and view before the image and its memory.
    vk::raii::DeviceMemory _memory = nullptr;
    vk::raii::Image _image = nullptr;
    vk::raii::ImageView _view = nullptr;
    vk::raii::Sampler _sampler = nullptr;
};
