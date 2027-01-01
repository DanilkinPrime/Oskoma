#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cstdint>
#include <memory>
#include <vector>

namespace oskoma {

using BodyId = std::uint32_t;
constexpr BodyId kNoBody = 0xffffffffu;

// Trigger: nothing bumps into it, it only reports dynamic bodies that enter.
enum class BodyType { Static, Dynamic, Trigger };
// size = full extents. Sphere: diameter is the largest axis. Capsule: upright,
// diameter is the larger of x and z, total height is y.
enum class ShapeType { Box, Sphere, Capsule };

struct BodySettings {
    ShapeType shape = ShapeType::Box;
    BodyType type = BodyType::Dynamic;
    glm::vec3 size{1.0f};
    float density = 1000.0f;       // kg per cubic meter
    float restitution = 0.1f;      // bounciness, 0..1
    bool lockRotation = false;     // for characters that must stay upright
};

struct RayHit {
    BodyId body = kNoBody;
    glm::vec3 point{0.0f};
    glm::vec3 normal{0.0f};
    float distance = 0.0f;
};

struct Contact {
    BodyId a, b;
    float speed;   // how fast the two bodies approached each other, m/s
    bool trigger;  // one of them is a trigger
};

// 3D rigid bodies on top of Jolt Physics. Units are meters, kilograms, seconds.
class PhysicsWorld {
public:
    PhysicsWorld();
    ~PhysicsWorld();
    PhysicsWorld(const PhysicsWorld&) = delete;
    PhysicsWorld& operator=(const PhysicsWorld&) = delete;

    bool Init();
    void Shutdown();

    BodyId Add(glm::vec3 position, glm::quat rotation, const BodySettings& settings);
    void Remove(BodyId id);
    // The calls below ignore static bodies where movement makes no sense.
    glm::vec3 Velocity(BodyId id) const;
    void SetVelocity(BodyId id, glm::vec3 velocity);
    glm::vec3 AngularVelocity(BodyId id) const;
    void SetAngularVelocity(BodyId id, glm::vec3 radiansPerSecond);
    void AddImpulse(BodyId id, glm::vec3 impulse);              // kg m/s
    void SetPosition(BodyId id, glm::vec3 position);            // teleport
    void SetRotation(BodyId id, glm::quat rotation);
    // Closest solid body (not a trigger) along the ray. `direction` need not be normalized.
    bool Raycast(glm::vec3 origin, glm::vec3 direction, float maxDistance, RayHit& hit,
                 BodyId ignore = kNoBody) const;

    void Step(float deltaTime);   // runs fixed 60 Hz steps
    // Pose blended between the last two steps, so motion is smooth at any frame rate.
    void GetPose(BodyId id, glm::vec3& position, glm::quat& rotation) const;
    std::vector<Contact> TakeContacts();   // new contacts since the last call

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace oskoma
