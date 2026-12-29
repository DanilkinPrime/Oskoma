#include "oskoma/MeshRenderer.h"
#include "oskoma/Mesh.h"
#include "oskoma/Texture.h"

#include <glad/gl.h>
#include <glm/gtc/matrix_inverse.hpp>

namespace oskoma {
namespace {

const char* kVertex = R"(#version 330 core
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;
uniform mat4 uViewProjection;
uniform mat4 uModel;
uniform mat3 uNormalMatrix;
out vec3 vWorld;
out vec3 vNormal;
out vec2 vUV;
void main() {
    vec4 world = uModel * vec4(aPosition, 1.0);
    vWorld = world.xyz;
    vNormal = uNormalMatrix * aNormal;
    vUV = aUV;
    gl_Position = uViewProjection * world;
})";

const char* kFragment = R"(#version 330 core
in vec3 vWorld;
in vec3 vNormal;
in vec2 vUV;
uniform vec4 uColor;
uniform sampler2D uTexture;
uniform int uTextured;
uniform vec3 uToLight;
uniform vec3 uLightColor;
uniform float uAmbient;
uniform vec3 uEye;
uniform float uHighlight;
out vec4 color;
void main() {
    vec4 base = uColor;
    if (uTextured != 0) base *= texture(uTexture, vUV);
    vec3 n = normalize(vNormal);
    if (!gl_FrontFacing) n = -n;
    float diffuse = max(dot(n, uToLight), 0.0);
    vec3 halfway = normalize(uToLight + normalize(uEye - vWorld));
    float specular = diffuse > 0.0 ? pow(max(dot(n, halfway), 0.0), 48.0) * 0.25 : 0.0;
    vec3 lit = base.rgb * (uAmbient + diffuse * uLightColor) + specular * uLightColor;
    color = vec4(mix(lit, vec3(1.0, 0.85, 0.3), uHighlight), 1.0);
})";

} // namespace

bool MeshRenderer::Create() { return m_shader.Create(kVertex, kFragment); }

void MeshRenderer::Begin(const glm::mat4& viewProjection, glm::vec3 eye, const Light& light) {
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    m_shader.Use();
    m_shader.Set("uViewProjection", viewProjection);
    m_shader.Set("uEye", eye);
    const float length = glm::length(light.direction);
    m_shader.Set("uToLight", length > 0.0f ? -light.direction / length : glm::vec3(0.0f, 1.0f, 0.0f));
    m_shader.Set("uLightColor", light.color);
    m_shader.Set("uAmbient", light.ambient);
    m_shader.Set("uTexture", 0);
}

void MeshRenderer::Draw(const Mesh& mesh, const glm::mat4& model, glm::vec4 tint, float highlight) {
    m_shader.Set("uModel", model);
    // A tiny offset keeps the matrix invertible when an object is scaled to zero.
    glm::mat3 linear(model);
    if (glm::abs(glm::determinant(linear)) < 1e-9f) linear += glm::mat3(1e-3f);
    m_shader.Set("uNormalMatrix", glm::inverseTranspose(linear));
    m_shader.Set("uColor", mesh.color * tint);
    m_shader.Set("uTextured", mesh.texture ? 1 : 0);
    m_shader.Set("uHighlight", highlight);
    if (mesh.texture) mesh.texture->Bind();
    mesh.Draw();
}

} // namespace oskoma
