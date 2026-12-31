#pragma once

#include "buffer.hpp"

class FrameResources
{
public:
    explicit FrameResources(const Device&);
    const UniformBuffer& uniforms() const { return _uniforms; }
    const vk::raii::Semaphore& imageAvailable() const { return _imageAvailable; }
    const vk::raii::Fence& fence() const { return _fence; }

private:
    UniformBuffer _uniforms;
    vk::raii::Semaphore _imageAvailable;
    vk::raii::Fence _fence;
};
