#include "engine/Camera.h"

#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>

namespace engine {

void Camera::setPerspective(float fovYRadians, float aspect, float near, float far) {
    projection_ = glm::perspective(fovYRadians, aspect, near, far);
    // GLM was designed for OpenGL's clip space; flip Y for Vulkan's.
    projection_[1][1] *= -1;
}

void Camera::update(Window& window, float deltaSeconds) {
    bool captured = window.isMouseButtonDown(GLFW_MOUSE_BUTTON_RIGHT);
    if (captured != wasCaptured_) {
        window.setCursorCaptured(captured);
        firstMouseSample_ = true;
        wasCaptured_ = captured;
    }

    if (captured) {
        double x, y;
        window.cursorPosition(x, y);
        if (firstMouseSample_) {
            lastMouseX_ = x;
            lastMouseY_ = y;
            firstMouseSample_ = false;
        }
        float dx = static_cast<float>(x - lastMouseX_);
        float dy = static_cast<float>(lastMouseY_ - y);  // inverted: screen Y grows downward
        lastMouseX_ = x;
        lastMouseY_ = y;

        yaw_ += dx * lookSensitivity_;
        pitch_ += dy * lookSensitivity_;
        pitch_ = std::clamp(pitch_, -89.0f, 89.0f);
    }

    glm::vec3 forward;
    forward.x = cosf(glm::radians(yaw_)) * cosf(glm::radians(pitch_));
    forward.y = sinf(glm::radians(pitch_));
    forward.z = sinf(glm::radians(yaw_)) * cosf(glm::radians(pitch_));
    forward = glm::normalize(forward);

    glm::vec3 right = glm::normalize(glm::cross(forward, glm::vec3(0.0f, 1.0f, 0.0f)));
    glm::vec3 up = glm::normalize(glm::cross(right, forward));

    float speed = moveSpeed_ * deltaSeconds;
    if (window.isKeyDown(GLFW_KEY_LEFT_SHIFT)) speed *= 3.0f;

    if (window.isKeyDown(GLFW_KEY_W)) position_ += forward * speed;
    if (window.isKeyDown(GLFW_KEY_S)) position_ -= forward * speed;
    if (window.isKeyDown(GLFW_KEY_A)) position_ -= right * speed;
    if (window.isKeyDown(GLFW_KEY_D)) position_ += right * speed;
    if (window.isKeyDown(GLFW_KEY_E)) position_ += up * speed;
    if (window.isKeyDown(GLFW_KEY_Q)) position_ -= up * speed;

    view_ = glm::lookAt(position_, position_ + forward, up);
}

}  // namespace engine
