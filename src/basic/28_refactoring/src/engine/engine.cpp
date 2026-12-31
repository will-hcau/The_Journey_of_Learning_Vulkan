#include "engine.hpp"

Engine::Engine(uint32_t width, uint32_t height, const char* title, const std::filesystem::path& shaderDirectory)
    // Construction follows member declaration order. The renderer needs the context,
    // and the context needs the window to create its presentation surface.
    : _window(width, height, title), _context(_window), _renderer(_context, _window, shaderDirectory)
{
    Logger::log(LogLevel::Info, "[Engine] Initialized");
}

void Engine::setLogLevel(LogLevel level)
{
    Logger::setLevel(level);
}

bool Engine::shouldClose() const
{
    return _window.shouldClose();
}

void Engine::pollEvents() const
{
    _window.pollEvents();
}

ModelHandle Engine::loadModel(const std::filesystem::path& path)
{
    return _renderer.loadModel(path);
}

SceneBounds Engine::modelBounds(ModelHandle handle) const
{
    return _renderer.modelBounds(handle);
}

float Engine::aspectRatio() const
{
    return _renderer.aspectRatio();
}

void Engine::render(const Scene& scene, const Camera& camera)
{
    _renderer.render(scene, camera);
}
