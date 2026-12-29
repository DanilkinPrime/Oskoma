#include "oskoma/PostProcess.h"

#include <glad/gl.h>

#include <algorithm>

namespace oskoma {
namespace {

const char* kVertex = R"(#version 330 core
out vec2 vUV;
void main() {
    vUV = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    gl_Position = vec4(vUV * 2.0 - 1.0, 0.0, 1.0);
})";

// Shrinks by half. The first step also keeps only what is brighter than the threshold.
const char* kDown = R"(#version 330 core
in vec2 vUV;
uniform sampler2D uSource;
uniform float uThreshold;
out vec4 color;
vec3 Fetch(vec2 offset) {
    vec3 c = texture(uSource, vUV + offset / vec2(textureSize(uSource, 0))).rgb;
    if (uThreshold >= 0.0) {
        c = min(c, vec3(50.0));   // one extreme pixel must not flash the screen
        float brightness = max(c.r, max(c.g, c.b));
        c *= max(brightness - uThreshold, 0.0) / max(brightness, 1e-4);
    }
    return c;
}
void main() {
    color = vec4((Fetch(vec2(-1, -1)) + Fetch(vec2(1, -1)) + Fetch(vec2(-1, 1)) + Fetch(vec2(1, 1))) * 0.25, 1.0);
})";

// 3x3 tent filter, added onto the next larger level.
const char* kUp = R"(#version 330 core
in vec2 vUV;
uniform sampler2D uSource;
out vec4 color;
void main() {
    vec2 t = 1.0 / vec2(textureSize(uSource, 0));
    vec3 sum = vec3(0.0);
    for (int x = -1; x <= 1; ++x)
        for (int y = -1; y <= 1; ++y)
            sum += texture(uSource, vUV + vec2(x, y) * t).rgb * float((2 - abs(x)) * (2 - abs(y))) / 16.0;
    color = vec4(sum, 1.0);
})";

const char* kComposite = R"(#version 330 core
in vec2 vUV;
uniform sampler2D uScene;
uniform sampler2D uBloom;
uniform float uIntensity;
uniform float uExposure;
uniform int uToneMapping;
out vec4 color;
// Krzysztof Narkowicz's fit of the ACES filmic curve.
vec3 Aces(vec3 x) {
    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}
void main() {
    vec3 c = texture(uScene, vUV).rgb + texture(uBloom, vUV).rgb * uIntensity;
    c *= uExposure;
    c = uToneMapping != 0 ? Aces(c) : clamp(c, 0.0, 1.0);
    color = vec4(pow(c, vec3(1.0 / 2.2)), 1.0);
})";

} // namespace

bool PostProcess::Create() {
    glGenVertexArrays(1, &m_vao);
    return m_down.Create(kVertex, kDown) && m_up.Create(kVertex, kUp) && m_composite.Create(kVertex, kComposite);
}

void PostProcess::Destroy() {
    if (m_vao) glDeleteVertexArrays(1, &m_vao);
    m_vao = 0;
    for (Framebuffer& level : m_levels) level.Destroy();
    m_down.Destroy();
    m_up.Destroy();
    m_composite.Destroy();
}

void PostProcess::Fullscreen() const {
    glBindVertexArray(m_vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
}

void PostProcess::Apply(const Framebuffer& hdr, const PostProcessSettings& settings, Framebuffer& output) {
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glActiveTexture(GL_TEXTURE0);
    const bool bloom = settings.bloom && settings.intensity > 0.0f;

    if (bloom) {
        m_down.Use();
        m_down.Set("uSource", 0);
        unsigned int source = hdr.Texture();
        for (int i = 0; i < kLevels; ++i) {
            m_levels[i].Bind(std::max(hdr.Width() >> (i + 1), 1), std::max(hdr.Height() >> (i + 1), 1));
            glBindTexture(GL_TEXTURE_2D, source);
            m_down.Set("uThreshold", i == 0 ? std::max(settings.threshold, 0.0f) : -1.0f);
            Fullscreen();
            source = m_levels[i].Texture();
        }
        m_up.Use();
        m_up.Set("uSource", 0);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        for (int i = kLevels - 1; i > 0; --i) {
            // Bind() would clear the level we want to add to, so bind without clearing.
            m_levels[i - 1].BindKeep();
            glBindTexture(GL_TEXTURE_2D, m_levels[i].Texture());
            Fullscreen();
        }
        glDisable(GL_BLEND);
    }

    output.Bind(hdr.Width(), hdr.Height());
    m_composite.Use();
    m_composite.Set("uScene", 0);
    m_composite.Set("uBloom", 1);
    // Levels add up, so divide to keep the strength independent of their number.
    m_composite.Set("uIntensity", bloom ? settings.intensity / kLevels * 2.0f : 0.0f);
    m_composite.Set("uExposure", std::max(settings.exposure, 0.0f));
    m_composite.Set("uToneMapping", settings.toneMapping ? 1 : 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, bloom ? m_levels[0].Texture() : 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, hdr.Texture());
    Fullscreen();
}

} // namespace oskoma
