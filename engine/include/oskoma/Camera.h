#pragma once
#include <glm/glm.hpp>

namespace oskoma {

// Orthographic camera for sprites: 1 unit = 1 pixel at zoom 1, +Y is up.
struct Camera2D {
    glm::vec2 position{0.0f};   // world point at the center of the screen
    float zoom = 1.0f;

    glm::mat4 ViewProjection(int width, int height) const;
    glm::vec2 ScreenToWorld(glm::vec2 screen, int width, int height) const;
};

// Perspective fly camera for 3D.
struct Camera3D {
    glm::vec3 position{0.0f, 1.5f, 6.0f};
    float yaw = -90.0f;         // degrees, -90 looks down -Z
    float pitch = -10.0f;
    float fov = 60.0f;

    glm::vec3 Forward() const;
    glm::vec3 Right() const;
    void Rotate(float yawDegrees, float pitchDegrees);
    glm::mat4 View() const;
    glm::mat4 Projection(int width, int height) const;
    glm::mat4 ViewProjection(int width, int height) const { return Projection(width, height) * View(); }
};

} // namespace oskoma
