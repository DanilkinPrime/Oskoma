#pragma once
#include "oskoma/Shader.h"
#include <glm/glm.hpp>
#include <vector>

namespace oskoma {

struct Vertex {
    glm::vec3 position;
    glm::vec3 color;
};

class Mesh {
public:
    Mesh() = default;
    ~Mesh() { Destroy(); }
    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;

    bool Create(const std::vector<Vertex>& vertices);   // triangle list
    bool CreateCube();
    void Destroy();
    void Draw(const glm::mat4& viewProjection, const glm::mat4& model) const;   // depth tested

private:
    Shader m_shader;
    unsigned int m_vao = 0;
    unsigned int m_vbo = 0;
    int m_count = 0;
};

} // namespace oskoma
