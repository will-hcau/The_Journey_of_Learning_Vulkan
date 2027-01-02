#include "application.hpp"

#include "applicationConfig.hpp"

Application::Application(const std::filesystem::path& directory)
    : _engine(applicationConfig::kWindowWidth, applicationConfig::kWindowHeight,
              applicationConfig::kWindowTitle, directory)
{
    // The application chooses the asset and scene composition. The engine owns its GPU resources.
    const auto model = _engine.loadModel(directory / applicationConfig::kScenePath);
    const auto bounds = _engine.modelBounds(model);
    _scene.add(model);
    // Hold a three-quarter view of the cafe so its roof and window edges stay visible.
    _camera.target = bounds.center;
    _camera.eye = bounds.center + glm::vec3{bounds.radius * 1.4F, -bounds.radius * 1.4F,
                                            bounds.radius * 0.55F};
    _camera.nearPlane = bounds.radius * 0.01F;
    _camera.farPlane = bounds.radius * 5.0F;
}

void Application::run()
{
    while (!_engine.shouldClose())
    {
        _engine.pollEvents();
        _engine.render(_scene, _camera);
    }
}
