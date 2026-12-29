#pragma once

namespace oskoma {

// An off-screen color + depth target.
class Framebuffer {
public:
    // hdr = 16-bit float color, which can hold values brighter than white.
    explicit Framebuffer(bool hdr = false) : m_hdr(hdr) {}
    Framebuffer(const Framebuffer&) = delete;
    Framebuffer& operator=(const Framebuffer&) = delete;
    ~Framebuffer() { Destroy(); }
    void Bind(int width, int height);   // resizes if needed, sets the viewport and clears
    void BindKeep() const;               // same, without resizing or clearing
    void Unbind() const;
    void Destroy();
    unsigned int Texture() const { return m_color; }
    int Width() const { return m_width; }
    int Height() const { return m_height; }

private:
    unsigned int m_fbo = 0, m_color = 0, m_depth = 0;
    int m_width = 0, m_height = 0;
    bool m_hdr = false;
};

} // namespace oskoma
