#include "application.hpp"

#include <chrono>

#include "applicationConfig.hpp"
#include "orbitCameraController.hpp"

Application::Application(const std::filesystem::path& directory)
    : _engine(applicationConfig::kWindowWidth, applicationConfig::kWindowHeight,
              applicationConfig::kWindowTitle, directory)
{
    // The application chooses the asset and scene composition. The engine owns its GPU resources.
    const auto model = _engine.loadModel(directory / applicationConfig::kScenePath);
    const auto bounds = _engine.modelBounds(model);

    _scene.add(model);
    _cameraController = std::make_unique<OrbitCameraController>(bounds.center, bounds.radius);
}

void Application::run()
{
    // Use elapsed time so camera movement is independent of the frame rate.
    const auto start = std::chrono::steady_clock::now();
    while (!_engine.shouldClose())
    {
        _engine.pollEvents();

        const float elapsed = std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();

        _cameraController->update(_camera, elapsed, _engine.aspectRatio());
        _engine.render(_scene, _camera);
    }
}
