#pragma once
#include "oskoma/Environment.h"
#include "oskoma/Light.h"
#include "oskoma/Shader.h"

namespace oskoma {

class Texture;

// Fills the background. Draw it first, before the meshes.
class SkyRenderer {
public:
    ~SkyRenderer() { Destroy(); }
    bool Create();
    void Destroy();
    // view and projection are the camera's; panorama may be nullptr.
    void Draw(const glm::mat4& view, const glm::mat4& projection, const Sky& sky,
              const Fog& fog, const Light& light, const Texture* panorama);

private:
    Shader m_shader;
    unsigned int m_vao = 0;
    unsigned int m_sampler = 0;
};

} // namespace oskoma
