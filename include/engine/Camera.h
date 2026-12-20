#pragma once

#include "engine/Window.h"

#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>

namespace engine {

// Free-fly camera: WASD + Q/E to move, hold the right mouse button and
// drag to look around. Produces view/projection matrices for the renderer.
class Camera {
public:
    void setPerspective(float fovYRadians, float aspect, float near, float far);
    void update(Window& window, float deltaSeconds);

    const glm::mat4& viewMatrix() const { return view_; }
    const glm::mat4& projectionMatrix() const { return projection_; }
    const glm::vec3& position() const { return position_; }

    glm::vec3 position_{0.0f, 1.5f, 4.0f};
    float yaw_ = -90.0f;    // degrees, facing -Z initially
    float pitch_ = 0.0f;    // degrees
    float moveSpeed_ = 3.5f;
    float lookSensitivity_ = 0.12f;

private:
    void recalculateView();

    glm::mat4 view_{1.0f};
    glm::mat4 projection_{1.0f};

    bool firstMouseSample_ = true;
    double lastMouseX_ = 0.0;
    double lastMouseY_ = 0.0;
    bool wasCaptured_ = false;
};

}  // namespace engine
