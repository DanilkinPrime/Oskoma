#include "oskoma/SpriteRenderer.h"
#include "oskoma/Texture.h"

#include <glad/gl.h>
#include <glm/gtc/matrix_transform.hpp>

namespace oskoma {
namespace {

const char* kVertex = R"(#version 330 core
layout(location = 0) in vec2 aPosition;
uniform mat4 uViewProjection;
uniform mat4 uModel;
out vec2 vUV;
void main() {
    vUV = aPosition + 0.5;
    gl_Position = uViewProjection * uModel * vec4(aPosition, 0.0, 1.0);
})";

const char* kFragment = R"(#version 330 core
in vec2 vUV;
uniform sampler2D uTexture;
uniform vec4 uTint;
out vec4 color;
void main() { color = texture(uTexture, vUV) * uTint; })";

} // namespace

bool SpriteRenderer::Create() {
    if (!m_shader.Create(kVertex, kFragment)) return false;

    // Unit quad centered on the origin, drawn as a triangle strip.
    const float quad[] = { -0.5f, -0.5f,  0.5f, -0.5f,  -0.5f, 0.5f,  0.5f, 0.5f };
    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
    glBindVertexArray(0);
    return true;
}

void SpriteRenderer::Destroy() {
    if (m_vbo) glDeleteBuffers(1, &m_vbo);
    if (m_vao) glDeleteVertexArrays(1, &m_vao);
    m_vao = m_vbo = 0;
    m_shader.Destroy();
}

void SpriteRenderer::Begin(const glm::mat4& viewProjection) {
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    m_shader.Use();
    m_shader.Set("uViewProjection", viewProjection);
    m_shader.Set("uTexture", 0);
}

void SpriteRenderer::Draw(const Texture& texture, glm::vec2 center, glm::vec2 size,
                          float rotationRadians, glm::vec4 tint) {
    glm::mat4 model = glm::translate(glm::mat4(1.0f), glm::vec3(center, 0.0f));
    model = glm::rotate(model, rotationRadians, glm::vec3(0.0f, 0.0f, 1.0f));
    model = glm::scale(model, glm::vec3(size, 1.0f));

    m_shader.Use();
    m_shader.Set("uModel", model);
    m_shader.Set("uTint", tint);
    texture.Bind();
    glBindVertexArray(m_vao);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glBindVertexArray(0);
}

} // namespace oskoma
