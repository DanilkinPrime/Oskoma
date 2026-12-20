#pragma once

#include "engine/Buffer.h"
#include "engine/Device.h"

#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>

#include <memory>
#include <string>
#include <vector>

namespace engine {

// A single GPU-resident mesh: vertex buffer, optional index buffer. Loaded
// either from an OBJ file (tinyobjloader) or built in code (e.g. a cube,
// for primitives that don't need a model file).
class Model {
public:
    struct Vertex {
        glm::vec3 position{};
        glm::vec3 normal{};
        glm::vec2 uv{};

        static std::vector<VkVertexInputBindingDescription> bindingDescriptions();
        static std::vector<VkVertexInputAttributeDescription> attributeDescriptions();

        bool operator==(const Vertex& other) const {
            return position == other.position && normal == other.normal && uv == other.uv;
        }
    };

    struct Data {
        std::vector<Vertex> vertices{};
        std::vector<uint32_t> indices{};
    };

    Model(Device& device, const Data& data);
    ~Model() = default;

    Model(const Model&) = delete;
    Model& operator=(const Model&) = delete;

    static std::unique_ptr<Model> createFromFile(Device& device, const std::string& filepath);
    static std::unique_ptr<Model> createCube(Device& device);
    static std::unique_ptr<Model> createPlane(Device& device, float size = 10.0f);

    void bind(VkCommandBuffer commandBuffer);
    void draw(VkCommandBuffer commandBuffer);

private:
    void createVertexBuffers(const std::vector<Vertex>& vertices);
    void createIndexBuffers(const std::vector<uint32_t>& indices);

    Device& device_;

    std::unique_ptr<Buffer> vertexBuffer_;
    uint32_t vertexCount_ = 0;

    bool hasIndexBuffer_ = false;
    std::unique_ptr<Buffer> indexBuffer_;
    uint32_t indexCount_ = 0;
};

}  // namespace engine
