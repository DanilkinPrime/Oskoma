#pragma once
#include "oskoma/PhysicsWorld.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cstdint>
#include <map>
#include <string>

namespace oskoma {

struct Transform {
    glm::vec3 position{0.0f};
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 scale{1.0f};   // size in meters (3D) or pixels (sprites)

    glm::mat4 Matrix() const {
        return glm::translate(glm::mat4(1.0f), position) * glm::mat4_cast(rotation)
             * glm::scale(glm::mat4(1.0f), scale);
    }
};

enum class PhysicsType { None, Static, Dynamic, Trigger };
enum class UiType { None, Panel, Text, Button, Image };

// Everything in a Scene. All the data here is saved in the scene file;
// set `model` for a 3D object or `sprite` for a 2D one.
class GameObject {
public:
    virtual ~GameObject() = default;

    virtual void Update(float deltaTime) { (void)deltaTime; }
    virtual void OnCollision(GameObject& other, float speed) { (void)other; (void)speed; }

    void Destroy() { m_destroyed = true; }
    bool IsDestroyed() const { return m_destroyed; }
    std::uint64_t Id() const { return m_id; }

    std::string name = "Object";
    std::string script;   // C# class, e.g. "Sandbox.Player"
    // Values of the script's [Export] fields that differ from the code: name -> JSON.
    std::map<std::string, std::string> fields;
    std::string model;    // "cube" or a .glb/.gltf/.obj asset
    std::string sprite;   // image asset
    std::string texture;  // image put on the 3D model
    float tiling = 1.0f;  // how often the texture repeats
    glm::vec4 color{1.0f};
    PhysicsType physics = PhysicsType::None;
    float density = 1000.0f;   // kg per cubic meter
    ShapeType collider = ShapeType::Box;
    float restitution = 0.1f;
    bool lockRotation = false;
    float glow = 0.0f;         // emitted light; above 0 it blooms
    bool visible = true;
    // User interface. When ui is set, the transform is a 2D rectangle (see Ui.h),
    // `color` is the background and `sprite` an optional image.
    UiType ui = UiType::None;
    int anchor = 0;
    std::string text;
    float fontSize = 24.0f;
    glm::vec4 textColor{1.0f};
    Transform transform;

private:
    friend class Scene;
    BodyId m_body = kNoBody;
    std::uint64_t m_id = 0;
    bool m_destroyed = false;
};

} // namespace oskoma
