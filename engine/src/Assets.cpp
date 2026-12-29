#include "oskoma/Assets.h"

#include <algorithm>
#include <cctype>

namespace fs = std::filesystem;

namespace oskoma {
namespace {

std::unique_ptr<Model> MakeCube() {
    std::vector<Vertex> vertices;
    for (int axis = 0; axis < 3; ++axis) {
        for (float side : {-1.0f, 1.0f}) {
            glm::vec3 n(0.0f), u(0.0f);
            n[axis] = side;
            u[(axis + 1) % 3] = 1.0f;
            const glm::vec3 v = glm::cross(n, u);   // keeps every face counter-clockwise
            const glm::vec2 corners[6] = {{0,0}, {1,0}, {1,1}, {0,0}, {1,1}, {0,1}};
            for (const glm::vec2& c : corners)
                vertices.push_back({0.5f * n + (c.x - 0.5f) * u + (c.y - 0.5f) * v, n, c});
        }
    }
    auto model = std::make_unique<Model>();
    model->meshes.push_back(std::make_unique<Mesh>());
    model->meshes.back()->Create(vertices);
    return model;
}

} // namespace

const Model* AssetLibrary::GetModel(const std::string& name) {
    if (name.empty()) return nullptr;
    const auto found = m_models.find(name);
    if (found != m_models.end()) return found->second.get();

    std::unique_ptr<Model> model;
    if (name == "cube") {
        model = MakeCube();
    } else {
        model = std::make_unique<Model>();
        if (!LoadModel(m_root / fs::u8path(name), *model)) model.reset();   // remember the failure
    }
    return (m_models[name] = std::move(model)).get();
}

const Texture* AssetLibrary::GetTexture(const std::string& name) {
    if (name.empty()) return nullptr;
    const auto found = m_textures.find(name);
    if (found != m_textures.end()) return found->second.get();

    auto texture = std::make_unique<Texture>();
    if (!texture->Load((m_root / fs::u8path(name)).string())) texture.reset();
    return (m_textures[name] = std::move(texture)).get();
}

std::vector<std::string> AssetLibrary::List(const std::vector<std::string>& extensions) const {
    std::vector<std::string> names;
    std::error_code error;
    fs::recursive_directory_iterator it(m_root, error), end;
    for (; !error && it != end; it.increment(error)) {
        std::string extension = it->path().extension().string();
        std::transform(extension.begin(), extension.end(), extension.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (std::find(extensions.begin(), extensions.end(), extension) != extensions.end())
            names.push_back(it->path().lexically_relative(m_root).generic_u8string());
    }
    std::sort(names.begin(), names.end());
    return names;
}

void AssetLibrary::Clear() {
    m_models.clear();
    m_textures.clear();
}

} // namespace oskoma
