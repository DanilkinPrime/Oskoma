#include "engine/Model.h"

#define TINYOBJLOADER_IMPLEMENTATION
#include <tiny_obj_loader.h>

#include <cstring>
#include <stdexcept>
#include <unordered_map>

namespace std {
template <>
struct hash<engine::Model::Vertex> {
    size_t operator()(engine::Model::Vertex const& vertex) const {
        size_t h1 = hash<float>()(vertex.position.x) ^ (hash<float>()(vertex.position.y) << 1) ^
                    (hash<float>()(vertex.position.z) << 2);
        size_t h2 = hash<float>()(vertex.normal.x) ^ (hash<float>()(vertex.normal.y) << 1) ^
                    (hash<float>()(vertex.normal.z) << 2);
        size_t h3 = hash<float>()(vertex.uv.x) ^ (hash<float>()(vertex.uv.y) << 1);
        return h1 ^ (h2 << 1) ^ (h3 << 2);
    }
};
}  // namespace std

namespace engine {

std::vector<VkVertexInputBindingDescription> Model::Vertex::bindingDescriptions() {
    std::vector<VkVertexInputBindingDescription> bindings(1);
    bindings[0].binding = 0;
    bindings[0].stride = sizeof(Vertex);
    bindings[0].inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
    return bindings;
}

std::vector<VkVertexInputAttributeDescription> Model::Vertex::attributeDescriptions() {
    std::vector<VkVertexInputAttributeDescription> attributes(3);
    attributes[0] = {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, position)};
    attributes[1] = {1, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, normal)};
    attributes[2] = {2, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(Vertex, uv)};
    return attributes;
}

Model::Model(Device& device, const Data& data) : device_(device) {
    createVertexBuffers(data.vertices);
    createIndexBuffers(data.indices);
}

void Model::createVertexBuffers(const std::vector<Vertex>& vertices) {
    vertexCount_ = static_cast<uint32_t>(vertices.size());
    VkDeviceSize bufferSize = sizeof(vertices[0]) * vertexCount_;
    uint32_t vertexSize = sizeof(vertices[0]);

    Buffer stagingBuffer(device_, vertexSize, vertexCount_, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                          VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    stagingBuffer.map();
    stagingBuffer.writeToBuffer((void*)vertices.data());

    vertexBuffer_ = std::make_unique<Buffer>(
        device_, vertexSize, vertexCount_,
        VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

    device_.copyBuffer(stagingBuffer.buffer(), vertexBuffer_->buffer(), bufferSize);
}

void Model::createIndexBuffers(const std::vector<uint32_t>& indices) {
    indexCount_ = static_cast<uint32_t>(indices.size());
    hasIndexBuffer_ = indexCount_ > 0;
    if (!hasIndexBuffer_) return;

    VkDeviceSize bufferSize = sizeof(indices[0]) * indexCount_;
    uint32_t indexSize = sizeof(indices[0]);

    Buffer stagingBuffer(device_, indexSize, indexCount_, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                          VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    stagingBuffer.map();
    stagingBuffer.writeToBuffer((void*)indices.data());

    indexBuffer_ = std::make_unique<Buffer>(
        device_, indexSize, indexCount_, VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

    device_.copyBuffer(stagingBuffer.buffer(), indexBuffer_->buffer(), bufferSize);
}

void Model::bind(VkCommandBuffer commandBuffer) {
    VkBuffer buffers[] = {vertexBuffer_->buffer()};
    VkDeviceSize offsets[] = {0};
    vkCmdBindVertexBuffers(commandBuffer, 0, 1, buffers, offsets);
    if (hasIndexBuffer_) {
        vkCmdBindIndexBuffer(commandBuffer, indexBuffer_->buffer(), 0, VK_INDEX_TYPE_UINT32);
    }
}

void Model::draw(VkCommandBuffer commandBuffer) {
    if (hasIndexBuffer_) {
        vkCmdDrawIndexed(commandBuffer, indexCount_, 1, 0, 0, 0);
    } else {
        vkCmdDraw(commandBuffer, vertexCount_, 1, 0, 0);
    }
}

std::unique_ptr<Model> Model::createFromFile(Device& device, const std::string& filepath) {
    tinyobj::attrib_t attrib;
    std::vector<tinyobj::shape_t> shapes;
    std::vector<tinyobj::material_t> materials;
    std::string warn, err;

    if (!tinyobj::LoadObj(&attrib, &shapes, &materials, &warn, &err, filepath.c_str())) {
        throw std::runtime_error("failed to load model '" + filepath + "': " + warn + err);
    }

    Data data;
    std::unordered_map<Vertex, uint32_t> uniqueVertices{};

    for (const auto& shape : shapes) {
        for (const auto& index : shape.mesh.indices) {
            Vertex vertex{};

            if (index.vertex_index >= 0) {
                vertex.position = {
                    attrib.vertices[3 * index.vertex_index + 0],
                    attrib.vertices[3 * index.vertex_index + 1],
                    attrib.vertices[3 * index.vertex_index + 2],
                };
            }

            if (index.normal_index >= 0) {
                vertex.normal = {
                    attrib.normals[3 * index.normal_index + 0],
                    attrib.normals[3 * index.normal_index + 1],
                    attrib.normals[3 * index.normal_index + 2],
                };
            }

            if (index.texcoord_index >= 0) {
                vertex.uv = {
                    attrib.texcoords[2 * index.texcoord_index + 0],
                    1.0f - attrib.texcoords[2 * index.texcoord_index + 1],
                };
            }

            if (uniqueVertices.count(vertex) == 0) {
                uniqueVertices[vertex] = static_cast<uint32_t>(data.vertices.size());
                data.vertices.push_back(vertex);
            }
            data.indices.push_back(uniqueVertices[vertex]);
        }
    }

    return std::make_unique<Model>(device, data);
}

std::unique_ptr<Model> Model::createCube(Device& device) {
    // 24 vertices (4 per face) so each face gets correct normals/UVs.
    Data data;
    data.vertices = {
        // +X
        {{0.5f, -0.5f, -0.5f}, {1, 0, 0}, {0, 1}}, {{0.5f, 0.5f, -0.5f}, {1, 0, 0}, {0, 0}},
        {{0.5f, 0.5f, 0.5f}, {1, 0, 0}, {1, 0}},   {{0.5f, -0.5f, 0.5f}, {1, 0, 0}, {1, 1}},
        // -X
        {{-0.5f, -0.5f, 0.5f}, {-1, 0, 0}, {0, 1}}, {{-0.5f, 0.5f, 0.5f}, {-1, 0, 0}, {0, 0}},
        {{-0.5f, 0.5f, -0.5f}, {-1, 0, 0}, {1, 0}}, {{-0.5f, -0.5f, -0.5f}, {-1, 0, 0}, {1, 1}},
        // +Y
        {{-0.5f, 0.5f, -0.5f}, {0, 1, 0}, {0, 1}}, {{-0.5f, 0.5f, 0.5f}, {0, 1, 0}, {0, 0}},
        {{0.5f, 0.5f, 0.5f}, {0, 1, 0}, {1, 0}},   {{0.5f, 0.5f, -0.5f}, {0, 1, 0}, {1, 1}},
        // -Y
        {{-0.5f, -0.5f, 0.5f}, {0, -1, 0}, {0, 1}}, {{-0.5f, -0.5f, -0.5f}, {0, -1, 0}, {0, 0}},
        {{0.5f, -0.5f, -0.5f}, {0, -1, 0}, {1, 0}}, {{0.5f, -0.5f, 0.5f}, {0, -1, 0}, {1, 1}},
        // +Z
        {{0.5f, -0.5f, 0.5f}, {0, 0, 1}, {0, 1}}, {{0.5f, 0.5f, 0.5f}, {0, 0, 1}, {0, 0}},
        {{-0.5f, 0.5f, 0.5f}, {0, 0, 1}, {1, 0}}, {{-0.5f, -0.5f, 0.5f}, {0, 0, 1}, {1, 1}},
        // -Z
        {{-0.5f, -0.5f, -0.5f}, {0, 0, -1}, {0, 1}}, {{-0.5f, 0.5f, -0.5f}, {0, 0, -1}, {0, 0}},
        {{0.5f, 0.5f, -0.5f}, {0, 0, -1}, {1, 0}},   {{0.5f, -0.5f, -0.5f}, {0, 0, -1}, {1, 1}},
    };

    for (uint32_t face = 0; face < 6; face++) {
        uint32_t base = face * 4;
        data.indices.insert(data.indices.end(), {base + 0, base + 1, base + 2, base + 0, base + 2,
                                                   base + 3});
    }

    return std::make_unique<Model>(device, data);
}

std::unique_ptr<Model> Model::createPlane(Device& device, float size) {
    float h = size * 0.5f;
    Data data;
    data.vertices = {
        {{-h, 0.0f, -h}, {0, 1, 0}, {0, 0}},
        {{h, 0.0f, -h}, {0, 1, 0}, {size, 0}},
        {{h, 0.0f, h}, {0, 1, 0}, {size, size}},
        {{-h, 0.0f, h}, {0, 1, 0}, {0, size}},
    };
    data.indices = {0, 1, 2, 0, 2, 3};
    return std::make_unique<Model>(device, data);
}

}  // namespace engine
