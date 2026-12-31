#pragma once

#include <glm/glm.hpp>

struct Camera
{
    glm::vec3 eye{0.0F, -1.0F, 1.0F};
    glm::vec3 target{0.0F};
    glm::vec3 up{0.0F, 0.0F, 1.0F};
    float verticalFov = 0.785398163F;
    float nearPlane = 0.01F;
    float farPlane = 100.0F;
};

struct CameraMatrices
{
    glm::mat4 model;
    glm::mat4 view;
    glm::mat4 proj;
};

CameraMatrices calculateCameraMatrices(const Camera&, float aspectRatio);
