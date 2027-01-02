#include "device.hpp"
#include "logger.hpp"

#include <cstring>
#include <ranges>
#include <stdexcept>

#include "vulkanConfig.hpp"

Device::Device(const VulkanInstance& instance, const vk::raii::SurfaceKHR& surface)
    : _surface(surface)
{
    // Select the first physical device satisfying every requirement of this chapter.
    const auto devices = instance.instance().enumeratePhysicalDevices();
    for (const auto& candidate : devices)
    {
        QueueFamilyIndices indices;
        if (suitable(candidate, indices))
        {
            _physicalDevice = candidate;
            _queueFamilies = indices;
            break;
        }
    }

    if (*_physicalDevice == vk::PhysicalDevice{})
        throw std::runtime_error("failed to find a suitable GPU");

    Logger::log(LogLevel::Info, "Selected GPU: ", _physicalDevice.getProperties().deviceName);

    const auto limits = _physicalDevice.getProperties().limits;
    const auto supportedSamples = limits.framebufferColorSampleCounts & limits.framebufferDepthSampleCounts;
    for (const auto samples : {vulkanConfig::kPreferredSampleCount, vk::SampleCountFlagBits::e2,
                               vk::SampleCountFlagBits::e1})
    {
        if (supportedSamples & samples)
        {
            _sampleCount = samples;
            break;
        }
    }
    Logger::log(LogLevel::Info, "[Device] Multisample count: ", vk::to_string(_sampleCount));

    // This example uses one queue that supports both graphics and presentation.
    const float priority = 0.5F;

    const vk::DeviceQueueCreateInfo queueInfo{
        .queueFamilyIndex = *_queueFamilies.graphicsAndPresent,
        .queueCount = 1,
        .pQueuePriorities = &priority};

    vk::StructureChain<vk::PhysicalDeviceFeatures2, vk::PhysicalDeviceVulkan11Features,
                       vk::PhysicalDeviceVulkan13Features, vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT> features{
        {},
        {.shaderDrawParameters = vulkanConfig::kRequireShaderDrawParameters},
        {.synchronization2 = vulkanConfig::kRequireSynchronization2,
         .dynamicRendering = vulkanConfig::kRequireDynamicRendering},
        {.extendedDynamicState = vulkanConfig::kRequireExtendedDynamicState}};

    const auto extensions = enabledExtensions();

    // Request only features verified during physical-device selection.
    const vk::DeviceCreateInfo info{
        .pNext = &features.get<vk::PhysicalDeviceFeatures2>(),
        .queueCreateInfoCount = 1,
        .pQueueCreateInfos = &queueInfo,
        .enabledExtensionCount = static_cast<uint32_t>(extensions.size()),
        .ppEnabledExtensionNames = extensions.data()};

    _device = vk::raii::Device(_physicalDevice, info);
    _graphicsQueue = _device.getQueue(*_queueFamilies.graphicsAndPresent, 0);
    Logger::log(LogLevel::Debug, "[Vulkan] Logical device created, queue family ", *_queueFamilies.graphicsAndPresent);

}

QueueFamilyIndices Device::findQueueFamilies(const vk::raii::PhysicalDevice& device) const
{
    QueueFamilyIndices result;
    const auto families = device.getQueueFamilyProperties();

    // Select the first queue family that supports both operations.
    for (uint32_t i = 0; i < families.size(); ++i)
    {
        const bool supportsGraphics = (families[i].queueFlags & vk::QueueFlagBits::eGraphics) != vk::QueueFlags{};
        const bool supportsPresentation = device.getSurfaceSupportKHR(i, *_surface);

        if (supportsGraphics && supportsPresentation)
        {
            result.graphicsAndPresent = i;
            break;
        }
    }

    return result;
}

bool Device::supportsExtensions(const vk::raii::PhysicalDevice& device) const
{
    const auto available = device.enumerateDeviceExtensionProperties();

    return std::ranges::all_of(vulkanConfig::kRequiredDeviceExtensions, [&available](const char* required) {
        return std::ranges::any_of(available, [required](const auto& extension) {
            return std::strcmp(extension.extensionName, required) == 0;
        });
    });
}

bool Device::supportsFeatures(const vk::raii::PhysicalDevice& device) const
{
    // Query the feature chain before enabling it on the logical device.
    const auto features = device.template getFeatures2<vk::PhysicalDeviceFeatures2,
        vk::PhysicalDeviceVulkan11Features, vk::PhysicalDeviceVulkan13Features,
        vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT>();

    const auto& vulkan11Features = features.template get<vk::PhysicalDeviceVulkan11Features>();
    const auto& vulkan13Features = features.template get<vk::PhysicalDeviceVulkan13Features>();
    const auto& dynamicStateFeatures = features.template get<vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT>();

    return (!vulkanConfig::kRequireShaderDrawParameters || vulkan11Features.shaderDrawParameters) &&
           (!vulkanConfig::kRequireDynamicRendering || vulkan13Features.dynamicRendering) &&
           (!vulkanConfig::kRequireSynchronization2 || vulkan13Features.synchronization2) &&
           (!vulkanConfig::kRequireExtendedDynamicState || dynamicStateFeatures.extendedDynamicState);
}

bool Device::suitable(const vk::raii::PhysicalDevice& device, QueueFamilyIndices& indices) const
{
    indices = findQueueFamilies(device);

    // A GPU is usable only when all application requirements are satisfied.
    return device.getProperties().apiVersion >= vulkanConfig::kApiVersion &&
           indices.complete() &&
           supportsExtensions(device) &&
           supportsFeatures(device);
}

std::vector<const char*> Device::enabledExtensions() const
{
    std::vector<const char*> result(vulkanConfig::kRequiredDeviceExtensions.begin(),
                                    vulkanConfig::kRequiredDeviceExtensions.end());

    const auto available = _physicalDevice.enumerateDeviceExtensionProperties();
    constexpr const char* kPortability = "VK_KHR_portability_subset";

    if (std::ranges::any_of(available, [kPortability](const auto& e) {
            return std::strcmp(e.extensionName, kPortability) == 0;
        }))
        result.push_back(kPortability);

    return result;
}
