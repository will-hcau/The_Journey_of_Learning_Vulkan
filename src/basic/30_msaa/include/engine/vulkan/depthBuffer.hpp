#pragma once

#include "device.hpp"

/** Owns one depth attachment for a frame slot, at the swapchain extent. */
class DepthBuffer
{
public:
    DepthBuffer(const Device&, vk::Extent2D, vk::SampleCountFlagBits);

    vk::Format format() const { return _format; }
    const vk::raii::ImageView& view() const { return _view; }

    // Prepare this image for the next render. The old contents are discarded.

    void prepare(const vk::raii::CommandBuffer&) const;

private:
    static vk::Format findFormat(const Device&);

    vk::Format _format;
    // Reverse destruction order releases the view and image before their memory.
    vk::raii::DeviceMemory _memory = nullptr;
    vk::raii::Image _image = nullptr;
    vk::raii::ImageView _view = nullptr;
};
