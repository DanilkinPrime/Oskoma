#include "oskoma/Texture.h"

#include <glad/gl.h>

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <cstdio>

namespace oskoma {

bool Texture::Load(const std::string& path) {
    Destroy();
    stbi_set_flip_vertically_on_load(1);   // OpenGL's origin is bottom-left
    int channels = 0;
    unsigned char* pixels = stbi_load(path.c_str(), &m_width, &m_height, &channels, 4);
    if (!pixels) {
        std::fprintf(stderr, "Cannot load texture '%s': %s\n", path.c_str(), stbi_failure_reason());
        return false;
    }
    const int width = m_width, height = m_height;
    const bool ok = Create(pixels, width, height);
    stbi_image_free(pixels);
    return ok;
}

bool Texture::Create(const unsigned char* pixels, int width, int height, bool repeat) {
    Destroy();
    if (!pixels || width <= 0 || height <= 0) return false;
    m_width = width;
    m_height = height;
    glGenTextures(1, &m_id);
    glBindTexture(GL_TEXTURE_2D, m_id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    // Nearest filtering keeps pixel art sharp.
    const GLint wrap = repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    return true;
}

void Texture::Destroy() {
    if (m_id) glDeleteTextures(1, &m_id);
    m_id = 0;
    m_width = m_height = 0;
}

void Texture::Bind() const {
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_id);
}

} // namespace oskoma
