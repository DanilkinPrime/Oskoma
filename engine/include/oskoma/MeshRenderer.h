#pragma once
#include "oskoma/Environment.h"
#include "oskoma/Light.h"
#include "oskoma/Shader.h"

namespace oskoma {

class Mesh;
class Texture;

// Blinn-Phong lighting with one directional light, shadow mapping and fog.
// Output is linear HDR: run it through PostProcess before showing it.
// Each frame: BeginShadows, DrawShadow per mesh, EndShadows, then Begin and Draw.
class MeshRenderer {
public:
    bool Create();
    ~MeshRenderer() { Destroy(); }
    void Destroy();

    // Depth pass seen from the light, covering the area around `focus`.
    void BeginShadows(const Light& light, const Shadows& shadows, glm::vec3 focus);
    void DrawShadow(const Mesh& mesh, const glm::mat4& model);
    void EndShadows();   // restores the previous framebuffer and viewport

    void Begin(const glm::mat4& viewProjection, glm::vec3 eye, const Light& light, const Fog& fog);   // shadows come from the last shadow pass
    // image replaces the mesh's own texture; tiling repeats it across the UVs.
    void Draw(const Mesh& mesh, const glm::mat4& model, glm::vec4 tint = glm::vec4(1.0f),
              float highlight = 0.0f, const Texture* image = nullptr, float tiling = 1.0f, float glow = 0.0f);

private:
    Shader m_shader;
    unsigned int m_repeat = 0;   // sampler for images assigned to objects
    Shader m_depthShader;
    unsigned int m_shadowFbo = 0, m_shadowMap = 0;
    glm::mat4 m_lightViewProjection{1.0f};
    float m_shadowStrength = 0.0f;
    float m_shadowTexel = 0.0f;   // size of one shadow map texel in meters
    int m_oldFbo = 0;
    int m_oldViewport[4] = {0, 0, 0, 0};
};

} // namespace oskoma
