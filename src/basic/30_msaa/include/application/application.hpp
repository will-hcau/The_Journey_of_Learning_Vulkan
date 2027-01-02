#pragma once

#include <filesystem>
#include <memory>

#include "cameraController.hpp"
#include "engine.hpp"

class Application
{
public:
    explicit Application(const std::filesystem::path& executableDirectory);
    void run();

private:
    Engine _engine;
    Scene _scene;
    Camera _camera;

    std::unique_ptr<CameraController> _cameraController;
};
