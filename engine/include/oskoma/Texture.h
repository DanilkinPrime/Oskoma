#pragma once
#include <string>

namespace oskoma {

class Texture {
public:
    Texture() = default;
    ~Texture() { Destroy(); }
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;

    bool Load(const std::string& path);   // PNG, JPG, BMP, TGA
    // RGBA, 8 bits per channel. repeat = tile instead of clamping at the edges.
    bool Create(const unsigned char* pixels, int width, int height, bool repeat = false);
    void Destroy();
    unsigned int Id() const { return m_id; }
    void Bind() const;
    int Width() const { return m_width; }
    int Height() const { return m_height; }

private:
    unsigned int m_id = 0;
    int m_width = 0;
    int m_height = 0;
};

} // namespace oskoma
