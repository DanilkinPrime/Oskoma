#pragma once
#include <glm/glm.hpp>
#include <vector>

namespace oskoma {

class Texture;

struct Vertex {
    glm::vec3 position;
    glm::vec3 normal;
    glm::vec2 uv;
};

// A triangle list on the GPU with its material. Drawn by MeshRenderer.
class Mesh {
public:
    Mesh() = default;
    ~Mesh() { Destroy(); }
    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;

    bool Create(const std::vector<Vertex>& vertices);
    void Destroy();
    void Draw() const;

    glm::vec4 color{1.0f};
    const Texture* texture = nullptr;   // not owned

private:
    unsigned int m_vao = 0;
    unsigned int m_vbo = 0;
    int m_count = 0;
};

} // namespace oskoma
