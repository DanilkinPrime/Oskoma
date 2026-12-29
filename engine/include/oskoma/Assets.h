#pragma once
#include "oskoma/Mesh.h"
#include "oskoma/Texture.h"

#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace oskoma {

// A loaded model: one mesh per material. Imported models are centered on the
// origin and scaled so their longest side is 1, the same as the built-in cube.
struct Model {
    std::vector<std::unique_ptr<Mesh>> meshes;
    std::vector<std::unique_ptr<Texture>> textures;
    glm::vec3 size{1.0f};
};

// Loads each file once. Names are paths relative to the asset folder, or "cube".
class AssetLibrary {
public:
    void SetRoot(std::filesystem::path root) { m_root = std::move(root); }
    const std::filesystem::path& Root() const { return m_root; }

    const Model* GetModel(const std::string& name);        // nullptr if it can't be loaded
    const Texture* GetTexture(const std::string& name);
    // Files under the root with one of the extensions, e.g. {".glb", ".obj"}.
    std::vector<std::string> List(const std::vector<std::string>& extensions) const;
    void Clear();   // frees GPU resources; failed files are retried afterwards

private:
    std::filesystem::path m_root;
    std::map<std::string, std::unique_ptr<Model>> m_models;
    std::map<std::string, std::unique_ptr<Texture>> m_textures;
};

// .glb, .gltf or .obj. Static geometry, base color and base color texture.
bool LoadModel(const std::filesystem::path& path, Model& model);

} // namespace oskoma
