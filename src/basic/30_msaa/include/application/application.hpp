#pragma once

#include <filesystem>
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
};
