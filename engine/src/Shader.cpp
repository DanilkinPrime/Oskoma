#include "oskoma/Shader.h"

#include <glad/gl.h>
#include <glm/gtc/type_ptr.hpp>

#include <cstdio>

namespace oskoma {
namespace {

GLuint Compile(GLenum type, const char* source) {
    const GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        std::fprintf(stderr, "Shader compile error:\n%s\n", log);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

} // namespace

bool Shader::Create(const char* vertexSource, const char* fragmentSource) {
    Destroy();
    const GLuint vs = Compile(GL_VERTEX_SHADER, vertexSource);
    const GLuint fs = Compile(GL_FRAGMENT_SHADER, fragmentSource);
    if (vs && fs) {
        m_id = glCreateProgram();
        glAttachShader(m_id, vs);
        glAttachShader(m_id, fs);
        glLinkProgram(m_id);
        GLint ok = 0;
        glGetProgramiv(m_id, GL_LINK_STATUS, &ok);
        if (!ok) {
            char log[1024];
            glGetProgramInfoLog(m_id, sizeof(log), nullptr, log);
            std::fprintf(stderr, "Shader link error:\n%s\n", log);
            Destroy();
        }
    }
    glDeleteShader(vs);
    glDeleteShader(fs);
    return m_id != 0;
}

void Shader::Destroy() {
    if (m_id) glDeleteProgram(m_id);
    m_id = 0;
}

void Shader::Use() const { glUseProgram(m_id); }

void Shader::Set(const char* name, const glm::mat4& value) const {
    glUniformMatrix4fv(glGetUniformLocation(m_id, name), 1, GL_FALSE, glm::value_ptr(value));
}
void Shader::Set(const char* name, const glm::vec4& value) const {
    glUniform4fv(glGetUniformLocation(m_id, name), 1, glm::value_ptr(value));
}
void Shader::Set(const char* name, int value) const {
    glUniform1i(glGetUniformLocation(m_id, name), value);
}

void Shader::Set(const char* name, float value) const {
    glUniform1f(glGetUniformLocation(m_id, name), value);
}
void Shader::Set(const char* name, const glm::vec3& value) const {
    glUniform3fv(glGetUniformLocation(m_id, name), 1, glm::value_ptr(value));
}
void Shader::Set(const char* name, const glm::mat3& value) const {
    glUniformMatrix3fv(glGetUniformLocation(m_id, name), 1, GL_FALSE, glm::value_ptr(value));
}

} // namespace oskoma
