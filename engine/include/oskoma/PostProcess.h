#pragma once
#include "oskoma/Environment.h"
#include "oskoma/Framebuffer.h"
#include "oskoma/Shader.h"

#include <array>

namespace oskoma {

// Turns a linear HDR image into a displayable one: bloom, ACES, gamma.
class PostProcess {
public:
    ~PostProcess() { Destroy(); }
    bool Create();
    void Destroy();
    // Resizes `output` to match `hdr` and leaves it bound.
    void Apply(const Framebuffer& hdr, const PostProcessSettings& settings, Framebuffer& output);

private:
    static constexpr int kLevels = 6;   // each half the size: wider and wider glow

    void Fullscreen() const;

    Shader m_down, m_up, m_composite;
    std::array<Framebuffer, kLevels> m_levels{Framebuffer(true), Framebuffer(true), Framebuffer(true),
                                              Framebuffer(true), Framebuffer(true), Framebuffer(true)};
    unsigned int m_vao = 0;
};

} // namespace oskoma
