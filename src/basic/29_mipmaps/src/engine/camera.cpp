#include "camera.hpp"

#include <glm/ext/matrix_clip_space.hpp>
#include <glm/gtc/matrix_transform.hpp>

CameraMatrices calculateCameraMatrices(const Camera& camera, float aspectRatio)
{
    // Vulkan uses a zero-to-one depth range. The model matrix stays identity here
    // because each draw supplies its own world transform.
    return {
        glm::mat4(1.0F),
        glm::lookAtRH(camera.eye, camera.target, camera.up),
        glm::perspectiveRH_ZO(camera.verticalFov, aspectRatio, camera.nearPlane, camera.farPlane)};
}
