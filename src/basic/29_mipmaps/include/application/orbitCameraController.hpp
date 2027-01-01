#pragma once

#include "cameraController.hpp"

#include <glm/glm.hpp>

class OrbitCameraController final : public CameraController
{
public:
    OrbitCameraController(glm::vec3 center, float radius);
    void update(Camera&, float elapsedSeconds, float aspectRatio) const override;

private:
    glm::vec3 _center;
    float _radius;
};
