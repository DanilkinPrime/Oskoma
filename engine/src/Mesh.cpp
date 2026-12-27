#include "oskoma/Mesh.h"

#include <glad/gl.h>

#include <cstddef>

namespace oskoma {
namespace {

const char* kVertex = R"(#version 330 core
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aColor;
uniform mat4 uMVP;
out vec3 vColor;
void main() {
    vColor = aColor;
    gl_Position = uMVP * vec4(aPosition, 1.0);
})";

const char* kFragment = R"(#version 330 core
in vec3 vColor;
out vec4 color;
void main() { color = vec4(vColor, 1.0); })";

} // namespace

bool Mesh::Create(const std::vector<Vertex>& vertices) {
    Destroy();
    if (vertices.empty() || !m_shader.Create(kVertex, kFragment)) return false;
    m_count = static_cast<int>(vertices.size());

    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, position)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, color)));
    glBindVertexArray(0);
    return true;
}

bool Mesh::CreateCube() {
    const glm::vec3 p[8] = {
        {-.5f,-.5f,-.5f}, {.5f,-.5f,-.5f}, {.5f,.5f,-.5f}, {-.5f,.5f,-.5f},
        {-.5f,-.5f, .5f}, {.5f,-.5f, .5f}, {.5f,.5f, .5f}, {-.5f,.5f, .5f},
    };
    // Corners of each face, counter-clockwise seen from outside.
    const int faces[6][4] = { {4,5,6,7}, {1,0,3,2}, {0,4,7,3}, {5,1,2,6}, {7,6,2,3}, {0,1,5,4} };
    const glm::vec3 colors[6] = {
        {.95f,.45f,.35f}, {.35f,.55f,.90f}, {.40f,.75f,.50f},
        {.95f,.75f,.30f}, {.70f,.50f,.85f}, {.35f,.75f,.80f},
    };

    std::vector<Vertex> vertices;
    for (int f = 0; f < 6; ++f)
        for (int i : {0, 1, 2, 0, 2, 3})
            vertices.push_back({p[faces[f][i]], colors[f]});
    return Create(vertices);
}

void Mesh::Destroy() {
    if (m_vbo) glDeleteBuffers(1, &m_vbo);
    if (m_vao) glDeleteVertexArrays(1, &m_vao);
    m_vao = m_vbo = 0;
    m_count = 0;
    m_shader.Destroy();
}

void Mesh::Draw(const glm::mat4& viewProjection, const glm::mat4& model) const {
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    m_shader.Use();
    m_shader.Set("uMVP", viewProjection * model);
    glBindVertexArray(m_vao);
    glDrawArrays(GL_TRIANGLES, 0, m_count);
    glBindVertexArray(0);
}

} // namespace oskoma
