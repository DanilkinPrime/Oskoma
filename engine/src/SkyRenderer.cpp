#include "oskoma/SkyRenderer.h"
#include "oskoma/Texture.h"

#include <glad/gl.h>

namespace oskoma {
namespace {

// One triangle that covers the screen; each pixel gets its view direction.
const char* kVertex = R"(#version 330 core
uniform mat4 uInverse;
out vec3 vRay;
void main() {
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2) * 2.0 - 1.0;
    vec4 far = uInverse * vec4(p, 1.0, 1.0);
    vRay = far.xyz / far.w;
    gl_Position = vec4(p, 0.0, 1.0);
})";

const char* kFragment = R"(#version 330 core
in vec3 vRay;
uniform vec3 uTop, uHorizon, uGround;
uniform sampler2D uPanorama;
uniform int uUsePanorama;
uniform vec3 uToSun, uSunColor;
uniform vec3 uFogColor;
uniform int uFog;
out vec4 color;
const float PI = 3.14159265;
void main() {
    vec3 ray = normalize(vRay);
    vec3 sky;
    if (uUsePanorama != 0) {
        vec2 uv = vec2(atan(ray.z, ray.x) / (2.0 * PI) + 0.5, asin(clamp(ray.y, -1.0, 1.0)) / PI + 0.5);
        sky = texture(uPanorama, uv).rgb;
    } else {
        sky = ray.y > 0.0 ? mix(uHorizon, uTop, pow(ray.y, 0.6))
                          : mix(uHorizon, uGround, smoothstep(0.0, 0.15, -ray.y));
        float sun = max(dot(ray, uToSun), 0.0);
        sky += uSunColor * 0.15 * pow(sun, 16.0);
    }
    // Hide the horizon in the fog so distant objects blend into the sky.
    if (uFog != 0) sky = mix(sky, uFogColor, 1.0 - smoothstep(0.0, 0.3, ray.y));
    vec3 linear = pow(max(sky, vec3(0.0)), vec3(2.2));
    // A sun disc far brighter than white, so that it blooms.
    if (uUsePanorama == 0)
        linear += uSunColor * 12.0 * smoothstep(0.9993, 0.9997, dot(ray, uToSun));
    color = vec4(linear, 1.0);
})";

} // namespace

bool SkyRenderer::Create() {
    if (!m_shader.Create(kVertex, kFragment)) return false;
    glGenVertexArrays(1, &m_vao);   // core profile needs one even without buffers
    // Smooth filtering and horizontal wrap, without changing the texture itself.
    glGenSamplers(1, &m_sampler);
    glSamplerParameteri(m_sampler, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glSamplerParameteri(m_sampler, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glSamplerParameteri(m_sampler, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glSamplerParameteri(m_sampler, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return true;
}

void SkyRenderer::Destroy() {
    if (m_vao) glDeleteVertexArrays(1, &m_vao);
    if (m_sampler) glDeleteSamplers(1, &m_sampler);
    m_vao = m_sampler = 0;
    m_shader.Destroy();
}

void SkyRenderer::Draw(const glm::mat4& view, const glm::mat4& projection, const Sky& sky,
                       const Fog& fog, const Light& light, const Texture* panorama) {
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    m_shader.Use();
    // Without the camera's translation the sky stays infinitely far away.
    m_shader.Set("uInverse", glm::inverse(projection * glm::mat4(glm::mat3(view))));
    m_shader.Set("uTop", sky.top);
    m_shader.Set("uHorizon", sky.horizon);
    m_shader.Set("uGround", sky.ground);
    const float length = glm::length(light.direction);
    m_shader.Set("uToSun", length > 0.0f ? -light.direction / length : glm::vec3(0.0f, 1.0f, 0.0f));
    m_shader.Set("uSunColor", light.color);
    m_shader.Set("uFog", fog.enabled ? 1 : 0);
    m_shader.Set("uFogColor", fog.color);
    m_shader.Set("uUsePanorama", panorama ? 1 : 0);
    m_shader.Set("uPanorama", 0);
    if (panorama) {
        panorama->Bind();
        glBindSampler(0, m_sampler);
    }
    glBindVertexArray(m_vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glBindSampler(0, 0);
}

} // namespace oskoma
