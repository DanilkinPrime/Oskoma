#include "oskoma/MeshRenderer.h"
#include "oskoma/Mesh.h"
#include "oskoma/Texture.h"

#include <glad/gl.h>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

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
uniform float uTiling;
uniform vec3 uFogColor;
uniform float uFogDensity;
uniform float uFogStart;
uniform float uGlow;
uniform sampler2DShadow uShadowMap;
uniform mat4 uLightViewProjection;
uniform float uShadowStrength;
uniform float uShadowTexel;

// 1 = fully lit, 0 = fully in shadow. 5x5 filtering softens the edges.
float Lit(vec3 n) {
    if (uShadowStrength <= 0.0) return 1.0;
    // Looking up slightly off the surface avoids self-shadow stripes.
    vec4 p = uLightViewProjection * vec4(vWorld + n * uShadowTexel * 2.0, 1.0);
    vec3 c = p.xyz / p.w * 0.5 + 0.5;
    if (c.z > 1.0 || any(lessThan(c.xy, vec2(0.0))) || any(greaterThan(c.xy, vec2(1.0)))) return 1.0;
    vec2 texel = 1.0 / vec2(textureSize(uShadowMap, 0));
    float sum = 0.0;
    for (int x = -2; x <= 2; ++x)
        for (int y = -2; y <= 2; ++y)
            sum += texture(uShadowMap, vec3(c.xy + vec2(x, y) * texel, c.z - 0.0002));
    return mix(1.0, sum / 25.0, uShadowStrength);
}

// Lighting is computed in linear space; colors and images are stored as sRGB.
vec3 Linear(vec3 c) { return pow(max(c, vec3(0.0)), vec3(2.2)); }
out vec4 color;
void main() {
    vec4 base = uColor;
    if (uTextured != 0) base *= texture(uTexture, vUV * uTiling);
    vec3 n = normalize(vNormal);
    if (!gl_FrontFacing) n = -n;
    float diffuse = max(dot(n, uToLight), 0.0);
    vec3 halfway = normalize(uToLight + normalize(uEye - vWorld));
    float specular = diffuse > 0.0 ? pow(max(dot(n, halfway), 0.0), 48.0) * 0.25 : 0.0;
    float lit01 = diffuse > 0.0 ? Lit(n) : 0.0;
    vec3 albedo = Linear(base.rgb);
    vec3 sun = Linear(uLightColor);
    vec3 lit = albedo * (pow(uAmbient, 2.2) + diffuse * lit01 * sun) + specular * lit01 * sun;
    lit += albedo * uGlow;
    float depth = max(distance(uEye, vWorld) - uFogStart, 0.0) * uFogDensity;
    lit = mix(Linear(uFogColor), lit, exp(-depth * depth));
    color = vec4(mix(lit, Linear(vec3(1.0, 0.85, 0.3)), uHighlight), 1.0);
})";

const char* kDepthVertex = R"(#version 330 core
layout(location = 0) in vec3 aPosition;
uniform mat4 uMVP;
void main() { gl_Position = uMVP * vec4(aPosition, 1.0); })";

const char* kDepthFragment = R"(#version 330 core
void main() {})";

constexpr int kShadowSize = 2048;

} // namespace

bool MeshRenderer::Create() {
    if (!m_depthShader.Create(kDepthVertex, kDepthFragment)) return false;
    glGenTextures(1, &m_shadowMap);
    glBindTexture(GL_TEXTURE_2D, m_shadowMap);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, kShadowSize, kShadowSize, 0,
                 GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    // Compare mode with linear filtering gives smooth samples in the shader.
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    GLint previous = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previous);
    glGenFramebuffers(1, &m_shadowFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, m_shadowFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, m_shadowMap, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    const bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(previous));
    if (!complete) return false;

    if (!m_shader.Create(kVertex, kFragment)) return false;
    glGenSamplers(1, &m_repeat);
    glSamplerParameteri(m_repeat, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glSamplerParameteri(m_repeat, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glSamplerParameteri(m_repeat, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glSamplerParameteri(m_repeat, GL_TEXTURE_WRAP_T, GL_REPEAT);
    return true;
}

void MeshRenderer::Destroy() {
    if (m_repeat) glDeleteSamplers(1, &m_repeat);
    if (m_shadowFbo) glDeleteFramebuffers(1, &m_shadowFbo);
    if (m_shadowMap) glDeleteTextures(1, &m_shadowMap);
    m_repeat = m_shadowFbo = m_shadowMap = 0;
    m_shader.Destroy();
    m_depthShader.Destroy();
}

void MeshRenderer::BeginShadows(const Light& light, const Shadows& shadows, glm::vec3 focus) {
    const float length = glm::length(light.direction);
    m_shadowStrength = shadows.enabled && length > 0.0f ? glm::clamp(shadows.strength, 0.0f, 1.0f) : 0.0f;

    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &m_oldFbo);
    glGetIntegerv(GL_VIEWPORT, m_oldViewport);
    glBindFramebuffer(GL_FRAMEBUFFER, m_shadowFbo);
    glViewport(0, 0, kShadowSize, kShadowSize);
    glClear(GL_DEPTH_BUFFER_BIT);
    if (m_shadowStrength <= 0.0f) return;

    const glm::vec3 direction = light.direction / length;
    const glm::vec3 up = glm::abs(direction.y) > 0.99f ? glm::vec3(0, 0, 1) : glm::vec3(0, 1, 0);
    const glm::mat4 view = glm::lookAt(glm::vec3(0.0f), direction, up);
    const float half = std::max(shadows.distance, 1.0f);
    m_shadowTexel = 2.0f * half / kShadowSize;
    // Move the area in whole texels, so edges don't shimmer as the camera moves.
    glm::vec3 center = glm::vec3(view * glm::vec4(focus, 1.0f));
    center.x = std::floor(center.x / m_shadowTexel) * m_shadowTexel;
    center.y = std::floor(center.y / m_shadowTexel) * m_shadowTexel;
    const glm::mat4 projection = glm::ortho(center.x - half, center.x + half, center.y - half, center.y + half,
                                            -center.z - 3.0f * half, -center.z + 3.0f * half);
    m_lightViewProjection = projection * view;

    glEnable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(2.0f, 4.0f);
    m_depthShader.Use();
}

void MeshRenderer::DrawShadow(const Mesh& mesh, const glm::mat4& model) {
    if (m_shadowStrength <= 0.0f) return;
    m_depthShader.Set("uMVP", m_lightViewProjection * model);
    mesh.Draw();
}

void MeshRenderer::EndShadows() {
    glDisable(GL_POLYGON_OFFSET_FILL);
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(m_oldFbo));
    glViewport(m_oldViewport[0], m_oldViewport[1], m_oldViewport[2], m_oldViewport[3]);
}

void MeshRenderer::Begin(const glm::mat4& viewProjection, glm::vec3 eye, const Light& light, const Fog& fog) {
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
    m_shader.Set("uFogColor", fog.color);
    m_shader.Set("uFogDensity", fog.enabled ? fog.density : 0.0f);
    m_shader.Set("uFogStart", fog.start);
    m_shader.Set("uShadowMap", 1);
    m_shader.Set("uLightViewProjection", m_lightViewProjection);
    m_shader.Set("uShadowStrength", m_shadowStrength);
    m_shader.Set("uShadowTexel", m_shadowTexel);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, m_shadowMap);
    glActiveTexture(GL_TEXTURE0);
}

void MeshRenderer::Draw(const Mesh& mesh, const glm::mat4& model, glm::vec4 tint, float highlight,
                        const Texture* image, float tiling, float glow) {
    m_shader.Set("uModel", model);
    // A tiny offset keeps the matrix invertible when an object is scaled to zero.
    glm::mat3 linear(model);
    if (glm::abs(glm::determinant(linear)) < 1e-9f) linear += glm::mat3(1e-3f);
    m_shader.Set("uNormalMatrix", glm::inverseTranspose(linear));
    m_shader.Set("uColor", mesh.color * tint);
    const Texture* texture = image ? image : mesh.texture;
    m_shader.Set("uTextured", texture ? 1 : 0);
    m_shader.Set("uTiling", image ? tiling : 1.0f);
    m_shader.Set("uHighlight", highlight);
    m_shader.Set("uGlow", glow);
    if (texture) texture->Bind();
    if (image) glBindSampler(0, m_repeat);
    mesh.Draw();
    glBindSampler(0, 0);
}

} // namespace oskoma
