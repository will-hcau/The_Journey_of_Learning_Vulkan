#include "orbitCameraController.hpp"

#include <algorithm>
#include <cmath>

#include <glm/gtc/constants.hpp>

#include "applicationConfig.hpp"
#include "camera.hpp"

OrbitCameraController::OrbitCameraController(glm::vec3 center, float radius)
    : _center(center), _radius(radius)
{
}

void OrbitCameraController::update(Camera& camera, float elapsedSeconds, float aspectRatio) const
{
    // Orbit around the imported scene bounds. Increase the distance for narrow windows.
    const float angle = elapsedSeconds * glm::radians(applicationConfig::kOrbitDegreesPerSecond);
    const float elevation = glm::radians(applicationConfig::kOrbitElevationDegrees);
    const float distance = _radius * 1.5F * std::max(1.0F, 1.0F / aspectRatio);

    camera.target = _center;
    camera.eye = _center + distance * glm::vec3(std::cos(angle), std::sin(angle), std::tan(elevation));
    // Scale the clipping planes with the scene so differently sized assets remain visible.
    camera.nearPlane = _radius * 0.01F;
    camera.farPlane = distance + _radius * 4.0F;
}
