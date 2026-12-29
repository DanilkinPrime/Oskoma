#pragma once
#include "oskoma/Light.h"
#include "oskoma/Shader.h"

namespace oskoma {

class Mesh;

// Blinn-Phong lighting with one directional light.
class MeshRenderer {
public:
    bool Create();
    void Destroy() { m_shader.Destroy(); }

    void Begin(const glm::mat4& viewProjection, glm::vec3 eye, const Light& light);
    void Draw(const Mesh& mesh, const glm::mat4& model, glm::vec4 tint = glm::vec4(1.0f), float highlight = 0.0f);

private:
    Shader m_shader;
};

} // namespace oskoma
