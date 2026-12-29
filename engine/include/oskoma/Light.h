#pragma once
#include <glm/glm.hpp>

namespace oskoma {

// One sun-like light for the whole scene.
struct Light {
    glm::vec3 direction{-0.4f, -1.0f, -0.6f};   // the way the light travels
    glm::vec3 color{1.0f, 0.96f, 0.9f};
    float ambient = 0.3f;
};

} // namespace oskoma
