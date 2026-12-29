#pragma once

namespace oskoma {

// An off-screen color + depth target, used for the editor viewport.
class Framebuffer {
public:
    ~Framebuffer() { Destroy(); }
    void Bind(int width, int height);   // resizes if needed, sets the viewport and clears
    void Unbind() const;
    void Destroy();
    unsigned int Texture() const { return m_color; }

private:
    unsigned int m_fbo = 0, m_color = 0, m_depth = 0;
    int m_width = 0, m_height = 0;
};

} // namespace oskoma
