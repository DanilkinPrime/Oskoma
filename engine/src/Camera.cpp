#include "oskoma/Camera.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>

namespace oskoma {

glm::mat4 Camera2D::ViewProjection(int width, int height) const {
    const float halfW = width * 0.5f / zoom;
    const float halfH = height * 0.5f / zoom;
    return glm::ortho(position.x - halfW, position.x + halfW,
                      position.y - halfH, position.y + halfH, -1.0f, 1.0f);
}

glm::vec2 Camera2D::ScreenToWorld(glm::vec2 screen, int width, int height) const {
    return position + glm::vec2(screen.x - width * 0.5f, height * 0.5f - screen.y) / zoom;
}

glm::vec3 Camera3D::Forward() const {
    const float y = glm::radians(yaw), p = glm::radians(pitch);
    return glm::normalize(glm::vec3(glm::cos(y) * glm::cos(p), glm::sin(p), glm::sin(y) * glm::cos(p)));
}

glm::vec3 Camera3D::Right() const {
    return glm::normalize(glm::cross(Forward(), glm::vec3(0.0f, 1.0f, 0.0f)));
}

void Camera3D::Rotate(float yawDegrees, float pitchDegrees) {
    yaw += yawDegrees;
    pitch = std::clamp(pitch + pitchDegrees, -89.0f, 89.0f);   // avoid flipping
}

glm::mat4 Camera3D::View() const {
    return glm::lookAt(position, position + Forward(), glm::vec3(0.0f, 1.0f, 0.0f));
}

glm::mat4 Camera3D::Projection(int width, int height) const {
    const float aspect = height > 0 ? static_cast<float>(width) / height : 1.0f;
    return glm::perspective(glm::radians(fov), aspect, 0.1f, 200.0f);
}

} // namespace oskoma
