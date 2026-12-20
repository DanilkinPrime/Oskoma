#pragma once

#include "engine/Model.h"
#include "engine/Texture.h"

#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <memory>
#include <vulkan/vulkan.h>

namespace engine {

struct TransformComponent {
    glm::vec3 translation{0.0f, 0.0f, 0.0f};
    glm::vec3 scale{1.0f, 1.0f, 1.0f};
    glm::vec3 rotation{0.0f, 0.0f, 0.0f};  // Euler angles, radians

    glm::mat4 mat4() const {
        glm::mat4 transform = glm::translate(glm::mat4{1.0f}, translation);
        transform = glm::rotate(transform, rotation.y, {0, 1, 0});
        transform = glm::rotate(transform, rotation.x, {1, 0, 0});
        transform = glm::rotate(transform, rotation.z, {0, 0, 1});
        transform = glm::scale(transform, scale);
        return transform;
    }

    glm::mat3 normalMatrix() const {
        // Correct for non-uniform scale: inverse-transpose of the upper 3x3.
        glm::mat3 m = glm::mat3(mat4());
        return glm::transpose(glm::inverse(m));
    }
};

// A single renderable thing in the scene: a mesh, a transform, a texture
// and the per-object descriptor set that binds that texture.
class GameObject {
public:
    GameObject(std::shared_ptr<Model> model, std::shared_ptr<Texture> texture)
        : model_(std::move(model)), texture_(std::move(texture)) {}

    Model& model() { return *model_; }
    Texture& texture() { return *texture_; }

    TransformComponent transform{};
    VkDescriptorSet descriptorSet = VK_NULL_HANDLE;  // owns the texture binding

private:
    std::shared_ptr<Model> model_;
    std::shared_ptr<Texture> texture_;
};

}  // namespace engine
