#pragma once
#include <glm/glm.hpp>

namespace oskoma {

class Shader {
public:
    Shader() = default;
    ~Shader() { Destroy(); }
    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    bool Create(const char* vertexSource, const char* fragmentSource);
    void Destroy();
    void Use() const;
    void Set(const char* name, const glm::mat4& value) const;   // call Use() first
    void Set(const char* name, const glm::vec4& value) const;
    void Set(const char* name, int value) const;
    void Set(const char* name, float value) const;
    void Set(const char* name, const glm::vec3& value) const;
    void Set(const char* name, const glm::mat3& value) const;

private:
    unsigned int m_id = 0;
};

} // namespace oskoma
