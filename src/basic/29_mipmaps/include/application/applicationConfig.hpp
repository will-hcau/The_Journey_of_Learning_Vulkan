#pragma once

#include <cstdint>

#include "logger.hpp"

namespace applicationConfig
{
inline constexpr LogLevel kLogLevel = LogLevel::Verbose;
inline constexpr uint32_t kWindowWidth = 800;
inline constexpr uint32_t kWindowHeight = 600;
inline constexpr const char* kWindowTitle = "Mipmap Checkerboard";
inline constexpr const char* kScenePath = "checkerboard/checkerboard.gltf";
inline constexpr float kOrbitDegreesPerSecond = 10.0F;
inline constexpr float kOrbitElevationDegrees = 18.0F;
}
