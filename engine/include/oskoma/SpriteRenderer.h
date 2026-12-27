#pragma once
#include "oskoma/Shader.h"
#include <glm/glm.hpp>

namespace oskoma {

class Texture;

class SpriteRenderer {
public:
    SpriteRenderer() = default;
    ~SpriteRenderer() { Destroy(); }
    SpriteRenderer(const SpriteRenderer&) = delete;
    SpriteRenderer& operator=(const SpriteRenderer&) = delete;

    bool Create();
    void Destroy();

    void Begin(const glm::mat4& viewProjection);   // enables blending, disables depth test
    void Draw(const Texture& texture, glm::vec2 center, glm::vec2 size,
              float rotationRadians = 0.0f, glm::vec4 tint = glm::vec4(1.0f));

private:
    Shader m_shader;
    unsigned int m_vao = 0;
    unsigned int m_vbo = 0;
};

} // namespace oskoma
