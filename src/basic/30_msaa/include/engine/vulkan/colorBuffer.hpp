#pragma once

#include "device.hpp"

/** Owns a multisampled color image used as the resolve source for one frame slot. */
class ColorBuffer
{
public:
    ColorBuffer(const Device&, vk::Format, vk::Extent2D, vk::SampleCountFlagBits);

    const vk::raii::ImageView& view() const { return _view; }

    void prepare(const vk::raii::CommandBuffer&) const;

private:
    vk::raii::DeviceMemory _memory = nullptr;
    vk::raii::Image _image = nullptr;
    vk::raii::ImageView _view = nullptr;
};
