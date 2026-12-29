#pragma once
#include <glm/glm.hpp>

#include <string>

namespace oskoma {

struct Fog {
    bool enabled = false;
    glm::vec3 color{0.62f, 0.69f, 0.78f};
    float density = 0.035f;   // higher is thicker
    float start = 8.0f;       // meters of clear air around the camera
};

struct Sky {
    std::string image;        // 360 degree panorama (2:1); empty = the gradient below
    glm::vec3 top{0.22f, 0.42f, 0.75f};
    glm::vec3 horizon{0.70f, 0.80f, 0.90f};
    glm::vec3 ground{0.25f, 0.24f, 0.23f};
};

struct Shadows {
    bool enabled = true;
    float strength = 1.0f;    // 0 = invisible, 1 = no direct light in shadow
    float distance = 20.0f;   // half size of the shadowed area in meters
};

struct PostProcessSettings {
    bool bloom = true;
    float threshold = 1.0f;   // brightness above this glows
    float intensity = 0.6f;
    bool toneMapping = true;  // ACES filmic curve
    float exposure = 1.0f;
};

} // namespace oskoma
