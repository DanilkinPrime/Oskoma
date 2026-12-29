#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cstdint>
#include <memory>
#include <vector>

namespace oskoma {

using BodyId = std::uint32_t;
constexpr BodyId kNoBody = 0xffffffffu;

enum class BodyType { Static, Dynamic };

struct Contact {
    BodyId a, b;
    float speed;   // how fast the two bodies approached each other, m/s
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

    BodyId AddBox(glm::vec3 position, glm::quat rotation, glm::vec3 size, BodyType type,
                  float density = 1000.0f);   // kg per cubic meter
    void Remove(BodyId id);
    void SetVelocity(BodyId id, glm::vec3 velocity);
    void SetPose(BodyId id, glm::vec3 position, glm::quat rotation);   // teleport

    void Step(float deltaTime);   // runs fixed 60 Hz steps
    // Pose blended between the last two steps, so motion is smooth at any frame rate.
    void GetPose(BodyId id, glm::vec3& position, glm::quat& rotation) const;
    std::vector<Contact> TakeContacts();   // new contacts since the last call

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace oskoma
