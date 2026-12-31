#pragma once

#include <filesystem>

#include "logger.hpp"
#include "renderer.hpp"

class Engine
{
public:
    Engine(uint32_t width, uint32_t height, const char* title, const std::filesystem::path& shaderDirectory);

    static void setLogLevel(LogLevel level);

    bool shouldClose() const;
    void pollEvents() const;

    ModelHandle loadModel(const std::filesystem::path&);
    SceneBounds modelBounds(ModelHandle) const;
    float aspectRatio() const;

    void render(const Scene&, const Camera&);

private:
    Window _window;
    VulkanContext _context;
    Renderer _renderer;
};
