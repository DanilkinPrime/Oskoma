#include "oskoma/Assets.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <nlohmann/json.hpp>
#include <stb_image.h>   // implemented in Texture.cpp

#define TINYGLTF_NO_INCLUDE_JSON
#define TINYGLTF_NO_INCLUDE_STB_IMAGE
#define TINYGLTF_NO_STB_IMAGE_WRITE
#define TINYGLTF_IMPLEMENTATION
#include <tiny_gltf.h>

#define TINYOBJLOADER_IMPLEMENTATION
#include <tiny_obj_loader.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <limits>

namespace fs = std::filesystem;

namespace oskoma {
namespace {

struct Part {
    std::vector<Vertex> vertices;
    glm::vec4 color{1.0f};
    int texture = -1;   // index into Model::textures
};

void FillFlatNormals(std::vector<Vertex>& v, size_t from) {
    for (size_t i = from; i + 2 < v.size(); i += 3) {
        const glm::vec3 n = glm::cross(v[i + 1].position - v[i].position, v[i + 2].position - v[i].position);
        const glm::vec3 unit = glm::length(n) > 0.0f ? glm::normalize(n) : glm::vec3(0, 1, 0);
        v[i].normal = v[i + 1].normal = v[i + 2].normal = unit;
    }
}

// ---- glTF ---------------------------------------------------------------------

// Reads element `i` of a float or unsigned integer accessor as up to 4 floats.
bool Read(const tinygltf::Model& gltf, int accessorIndex, size_t i, float* out, int count) {
    if (accessorIndex < 0 || accessorIndex >= static_cast<int>(gltf.accessors.size())) return false;
    const auto& accessor = gltf.accessors[accessorIndex];
    if (i >= accessor.count || accessor.bufferView < 0) return false;
    const auto& view = gltf.bufferViews[accessor.bufferView];
    const auto& data = gltf.buffers[view.buffer].data;
    const int size = tinygltf::GetComponentSizeInBytes(accessor.componentType);
    const int stride = accessor.ByteStride(view);
    const int components = tinygltf::GetNumComponentsInType(accessor.type);
    if (size <= 0 || stride <= 0) return false;
    const size_t offset = view.byteOffset + accessor.byteOffset + i * stride;
    if (offset + static_cast<size_t>(size * std::min(count, components)) > data.size()) return false;

    for (int c = 0; c < count && c < components; ++c) {
        const unsigned char* p = data.data() + offset + c * size;
        if (accessor.componentType == TINYGLTF_COMPONENT_TYPE_FLOAT) {
            std::memcpy(&out[c], p, sizeof(float));
        } else {
            std::uint32_t value = 0;
            std::memcpy(&value, p, size);   // glTF is little-endian
            const float max = size == 1 ? 255.0f : 65535.0f;
            out[c] = accessor.normalized ? value / max : static_cast<float>(value);
        }
    }
    return true;
}

size_t ReadIndex(const tinygltf::Model& gltf, int accessorIndex, size_t i) {
    const auto& accessor = gltf.accessors[accessorIndex];
    const auto& view = gltf.bufferViews[accessor.bufferView];
    const int size = tinygltf::GetComponentSizeInBytes(accessor.componentType);
    const size_t offset = view.byteOffset + accessor.byteOffset + i * accessor.ByteStride(view);
    std::uint32_t value = 0;
    if (size > 0 && size <= 4 && offset + size <= gltf.buffers[view.buffer].data.size())
        std::memcpy(&value, gltf.buffers[view.buffer].data.data() + offset, size);
    return value;
}

void AddNode(const tinygltf::Model& gltf, int nodeIndex, const glm::mat4& parent,
             std::vector<Part>& parts, int depth) {
    if (depth > 64) return;   // guards against a cyclic file
    const tinygltf::Node& node = gltf.nodes.at(nodeIndex);

    glm::mat4 local(1.0f);
    if (node.matrix.size() == 16) {
        for (int i = 0; i < 16; ++i) glm::value_ptr(local)[i] = static_cast<float>(node.matrix[i]);
    } else {
        const auto& t = node.translation;
        const auto& r = node.rotation;
        const auto& s = node.scale;
        if (t.size() == 3) local = glm::translate(local, glm::vec3(t[0], t[1], t[2]));
        if (r.size() == 4) local *= glm::mat4_cast(glm::quat(float(r[3]), float(r[0]), float(r[1]), float(r[2])));
        if (s.size() == 3) local = glm::scale(local, glm::vec3(s[0], s[1], s[2]));
    }
    const glm::mat4 world = parent * local;
    const glm::mat3 normalMatrix = glm::transpose(glm::inverse(glm::mat3(world)));

    if (node.mesh >= 0) {
        for (const auto& primitive : gltf.meshes.at(node.mesh).primitives) {
            if (primitive.mode != TINYGLTF_MODE_TRIANGLES && primitive.mode != -1) continue;
            const auto attribute = [&](const char* name) {
                const auto found = primitive.attributes.find(name);
                return found == primitive.attributes.end() ? -1 : found->second;
            };
            const int positions = attribute("POSITION"), normals = attribute("NORMAL"), uvs = attribute("TEXCOORD_0");
            if (positions < 0) continue;

            Part part;
            if (primitive.material >= 0) {
                const auto& pbr = gltf.materials.at(primitive.material).pbrMetallicRoughness;
                if (pbr.baseColorFactor.size() == 4)
                    for (int i = 0; i < 4; ++i) part.color[i] = static_cast<float>(pbr.baseColorFactor[i]);
                const int texture = pbr.baseColorTexture.index;
                if (texture >= 0) part.texture = gltf.textures.at(texture).source;
            }

            const bool indexed = primitive.indices >= 0;
            const size_t count = indexed ? gltf.accessors.at(primitive.indices).count
                                         : gltf.accessors.at(positions).count;
            for (size_t i = 0; i + 2 < count; i += 3) {
                for (size_t k = 0; k < 3; ++k) {
                    const size_t index = indexed ? ReadIndex(gltf, primitive.indices, i + k) : i + k;
                    Vertex v{glm::vec3(0.0f), glm::vec3(0, 1, 0), glm::vec2(0.0f)};
                    Read(gltf, positions, index, &v.position.x, 3);
                    v.position = glm::vec3(world * glm::vec4(v.position, 1.0f));
                    if (Read(gltf, normals, index, &v.normal.x, 3)) v.normal = glm::normalize(normalMatrix * v.normal);
                    Read(gltf, uvs, index, &v.uv.x, 2);
                    part.vertices.push_back(v);
                }
            }
            if (normals < 0) FillFlatNormals(part.vertices, 0);
            parts.push_back(std::move(part));
        }
    }
    for (int child : node.children) AddNode(gltf, child, world, parts, depth + 1);
}

bool LoadGltf(const fs::path& path, Model& model, std::vector<Part>& parts) {
    tinygltf::TinyGLTF loader;
    tinygltf::Model gltf;
    std::string error, warning;
    stbi_set_flip_vertically_on_load(0);   // glTF's UV origin is the top-left corner
    const bool ok = path.extension() == ".gltf"
        ? loader.LoadASCIIFromFile(&gltf, &error, &warning, path.string())
        : loader.LoadBinaryFromFile(&gltf, &error, &warning, path.string());
    if (!ok) {
        std::fprintf(stderr, "Cannot load '%s': %s\n", path.string().c_str(), error.c_str());
        return false;
    }
    for (const auto& image : gltf.images) {
        auto texture = std::make_unique<Texture>();
        if (image.component == 4 && image.bits == 8 && !image.image.empty())
            texture->Create(image.image.data(), image.width, image.height, true);
        model.textures.push_back(std::move(texture));
    }
    if (gltf.scenes.empty()) return false;
    const int scene = gltf.defaultScene >= 0 ? gltf.defaultScene : 0;
    for (int node : gltf.scenes.at(scene).nodes) AddNode(gltf, node, glm::mat4(1.0f), parts, 0);
    return true;
}

// ---- OBJ ----------------------------------------------------------------------

bool LoadObj(const fs::path& path, Model& model, std::vector<Part>& parts) {
    tinyobj::ObjReaderConfig config;   // triangulates; finds the .mtl next to the .obj
    tinyobj::ObjReader reader;
    if (!reader.ParseFromFile(path.string(), config)) {
        std::fprintf(stderr, "Cannot load '%s': %s\n", path.string().c_str(), reader.Error().c_str());
        return false;
    }
    const auto& attributes = reader.GetAttrib();
    const auto& materials = reader.GetMaterials();
    parts.resize(materials.size() + 1);   // the last one is for faces without a material
    for (size_t i = 0; i < materials.size(); ++i) {
        const auto& m = materials[i];
        parts[i].color = {m.diffuse[0], m.diffuse[1], m.diffuse[2], 1.0f};
        if (m.diffuse_texname.empty()) continue;
        auto texture = std::make_unique<Texture>();
        if (texture->Load((path.parent_path() / m.diffuse_texname).string())) {
            parts[i].texture = static_cast<int>(model.textures.size());
            parts[i].color = glm::vec4(1.0f);
            model.textures.push_back(std::move(texture));
        }
    }

    for (const auto& shape : reader.GetShapes()) {
        for (size_t face = 0; face * 3 + 2 < shape.mesh.indices.size(); ++face) {
            const int material = face < shape.mesh.material_ids.size() ? shape.mesh.material_ids[face] : -1;
            Part& part = material >= 0 && material < static_cast<int>(materials.size()) ? parts[material] : parts.back();
            const size_t start = part.vertices.size();
            bool hasNormals = true;
            for (size_t k = 0; k < 3; ++k) {
                const tinyobj::index_t index = shape.mesh.indices[face * 3 + k];
                Vertex v{glm::vec3(0.0f), glm::vec3(0, 1, 0), glm::vec2(0.0f)};
                for (int c = 0; c < 3; ++c) v.position[c] = attributes.vertices.at(3 * index.vertex_index + c);
                if (index.normal_index >= 0)
                    for (int c = 0; c < 3; ++c) v.normal[c] = attributes.normals.at(3 * index.normal_index + c);
                else
                    hasNormals = false;
                if (index.texcoord_index >= 0)
                    for (int c = 0; c < 2; ++c) v.uv[c] = attributes.texcoords.at(2 * index.texcoord_index + c);
                part.vertices.push_back(v);
            }
            if (!hasNormals) FillFlatNormals(part.vertices, start);
        }
    }
    return true;
}

} // namespace

bool LoadModel(const fs::path& path, Model& model) {
    std::vector<Part> parts;
    std::string extension = path.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    try {   // a damaged file must not take the editor down
        if (extension == ".glb" || extension == ".gltf") {
            if (!LoadGltf(path, model, parts)) return false;
        } else if (extension == ".obj") {
            if (!LoadObj(path, model, parts)) return false;
        } else {
            return false;
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Cannot load '%s': %s\n", path.string().c_str(), e.what());
        return false;
    }

    glm::vec3 low(std::numeric_limits<float>::max()), high(std::numeric_limits<float>::lowest());
    for (const Part& part : parts)
        for (const Vertex& v : part.vertices) {
            low = glm::min(low, v.position);
            high = glm::max(high, v.position);
        }
    const glm::vec3 extent = high - low;
    const float longest = std::max({extent.x, extent.y, extent.z});
    if (!(longest > 0.0f)) return false;   // empty model
    const glm::vec3 center = (low + high) * 0.5f;
    model.size = extent / longest;

    for (Part& part : parts) {
        if (part.vertices.empty()) continue;
        for (Vertex& v : part.vertices) v.position = (v.position - center) / longest;
        auto mesh = std::make_unique<Mesh>();
        mesh->Create(part.vertices);
        mesh->color = part.color;
        if (part.texture >= 0 && part.texture < static_cast<int>(model.textures.size())
            && model.textures[part.texture]->Id())
            mesh->texture = model.textures[part.texture].get();
        model.meshes.push_back(std::move(mesh));
    }
    return true;
}

} // namespace oskoma
