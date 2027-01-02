#pragma once

#include <array>
#include <cstdint>

#include <vulkan/vulkan_raii.hpp>

namespace vulkanConfig
{
// Vulkan application and engine identification
inline constexpr const char* kApplicationName = "Lowpoly City";
inline constexpr const char* kEngineName = "Example Engine";

/** @brief Vulkan application version reported during instance creation. */
inline constexpr uint32_t kApplicationVersion = VK_MAKE_VERSION(1, 0, 0);

/** @brief Engine version reported during instance creation. */
inline constexpr uint32_t kEngineVersion = VK_MAKE_VERSION(1, 0, 0);

/** @brief Vulkan API version required by this chapter. */
inline constexpr uint32_t kApiVersion = vk::ApiVersion14;

// Instance and device extension requirements

inline constexpr std::array<const char*, 0> kRequiredInstanceExtensions = {};

inline constexpr std::array<const char*, 1> kRequiredDeviceExtensions = {
    vk::KHRSwapchainExtensionName};

// Device feature requirements

inline constexpr bool kRequireShaderDrawParameters = true;
inline constexpr bool kRequireDynamicRendering = true;
inline constexpr bool kRequireSynchronization2 = true;
inline constexpr bool kRequireExtendedDynamicState = true;

// Prefer 4x MSAA and fall back to the next supported count on the selected GPU.
inline constexpr vk::SampleCountFlagBits kPreferredSampleCount = vk::SampleCountFlagBits::e4;

// Validation configuration

#ifdef VULKAN_ENABLE_VALIDATION
inline constexpr std::array<const char*, 1> kValidationLayers = {
    "VK_LAYER_KHRONOS_validation"};
#endif
}
