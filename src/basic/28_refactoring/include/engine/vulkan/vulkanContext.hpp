#pragma once

#include "device.hpp"
#include "vulkanInstance.hpp"

class VulkanContext
{
public:
    explicit VulkanContext(const Window& window);
    const Device& device() const { return _device; }
    const vk::raii::SurfaceKHR& surface() const { return _surface; }

private:
    VulkanInstance _instance;
    vk::raii::SurfaceKHR _surface;
    Device _device;
};
