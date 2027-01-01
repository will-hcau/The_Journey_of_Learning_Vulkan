#include "vulkanContext.hpp"

#include "logger.hpp"

VulkanContext::VulkanContext(const Window& window)
    // The surface must exist before selecting a device with presentation support.
    : _surface(_instance.createSurface(window)), _device(_instance, _surface)
{
    Logger::log(LogLevel::Info, "[Vulkan] Context initialized");
}
