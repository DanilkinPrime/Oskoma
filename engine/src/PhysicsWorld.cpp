#include "oskoma/PhysicsWorld.h"

// Jolt.h must come before any other Jolt header.
#include <Jolt/Jolt.h>

#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/RegisterTypes.h>

#include <algorithm>
#include <mutex>
#include <thread>
#include <unordered_map>

namespace oskoma {
namespace {

// Two layers: static geometry never needs to be tested against itself.
namespace Layers {
constexpr JPH::ObjectLayer kStatic = 0;
constexpr JPH::ObjectLayer kMoving = 1;
}

class BroadPhaseLayers final : public JPH::BroadPhaseLayerInterface {
public:
    JPH::uint GetNumBroadPhaseLayers() const override { return 2; }
    JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer layer) const override {
        return JPH::BroadPhaseLayer(static_cast<JPH::BroadPhaseLayer::Type>(layer));
    }
#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
    const char* GetBroadPhaseLayerName(JPH::BroadPhaseLayer) const override { return "Layer"; }
#endif
};

class ObjectVsBroadPhase final : public JPH::ObjectVsBroadPhaseLayerFilter {
public:
    bool ShouldCollide(JPH::ObjectLayer layer, JPH::BroadPhaseLayer other) const override {
        return layer == Layers::kMoving || other == JPH::BroadPhaseLayer(Layers::kMoving);
    }
};

class ObjectPairs final : public JPH::ObjectLayerPairFilter {
public:
    bool ShouldCollide(JPH::ObjectLayer a, JPH::ObjectLayer b) const override {
        return a == Layers::kMoving || b == Layers::kMoving;
    }
};

// Jolt calls this from worker threads, so only record the event here.
class Contacts final : public JPH::ContactListener {
public:
    void OnContactAdded(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& manifold,
                        JPH::ContactSettings&) override {
        const JPH::RVec3 point = manifold.GetWorldSpaceContactPointOn1(0);
        const float speed = (a.GetPointVelocity(point) - b.GetPointVelocity(point)).Dot(manifold.mWorldSpaceNormal);
        const std::lock_guard<std::mutex> lock(mutex);
        events.push_back({a.GetID().GetIndexAndSequenceNumber(), b.GetID().GetIndexAndSequenceNumber(),
                          std::max(speed, 0.0f)});
    }
    std::mutex mutex;
    std::vector<Contact> events;
};

struct Pose {
    glm::vec3 position;
    glm::quat rotation;
};

int s_worlds = 0;   // Jolt's type registry is global

} // namespace

struct PhysicsWorld::Impl {
    static constexpr float kStep = 1.0f / 60.0f;

    BroadPhaseLayers broadPhaseLayers;
    ObjectVsBroadPhase objectVsBroadPhase;
    ObjectPairs objectPairs;
    Contacts contacts;
    JPH::TempAllocatorImpl allocator{10 * 1024 * 1024};
    JPH::JobSystemThreadPool jobs{JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers,
                                  std::max(1, static_cast<int>(std::thread::hardware_concurrency()) - 1)};
    JPH::PhysicsSystem system;
    std::unordered_map<BodyId, Pose> previous;
    float accumulator = 0.0f;

    Pose Current(BodyId id) const {
        JPH::RVec3 p;
        JPH::Quat q;
        system.GetBodyInterface().GetPositionAndRotation(JPH::BodyID(id), p, q);
        return {{static_cast<float>(p.GetX()), static_cast<float>(p.GetY()), static_cast<float>(p.GetZ())},
                glm::quat(q.GetW(), q.GetX(), q.GetY(), q.GetZ())};
    }
};

PhysicsWorld::PhysicsWorld() = default;
PhysicsWorld::~PhysicsWorld() { Shutdown(); }

bool PhysicsWorld::Init() {
    if (m_impl) return true;
    if (s_worlds++ == 0) {
        JPH::RegisterDefaultAllocator();   // must precede any Jolt allocation
        JPH::Factory::sInstance = new JPH::Factory();
        JPH::RegisterTypes();
    }
    m_impl = std::make_unique<Impl>();
    m_impl->system.Init(4096, 0, 4096, 2048, m_impl->broadPhaseLayers,
                        m_impl->objectVsBroadPhase, m_impl->objectPairs);
    m_impl->system.SetContactListener(&m_impl->contacts);
    return true;
}

void PhysicsWorld::Shutdown() {
    if (!m_impl) return;
    while (!m_impl->previous.empty()) Remove(m_impl->previous.begin()->first);
    m_impl.reset();
    if (--s_worlds == 0) {
        JPH::UnregisterTypes();
        delete JPH::Factory::sInstance;
        JPH::Factory::sInstance = nullptr;
    }
}

BodyId PhysicsWorld::AddBox(glm::vec3 position, glm::quat rotation, glm::vec3 size, BodyType type,
                            float density) {
    if (!m_impl) return kNoBody;
    const glm::vec3 half = glm::max(size * 0.5f, glm::vec3(0.01f));
    const float radius = std::min(0.05f, std::min({half.x, half.y, half.z}) * 0.5f);
    const bool dynamic = type == BodyType::Dynamic;
    rotation = glm::normalize(rotation);

    JPH::Ref<JPH::BoxShape> shape = new JPH::BoxShape(JPH::Vec3(half.x, half.y, half.z), radius);
    shape->SetDensity(density);
    JPH::BodyCreationSettings settings(
        shape,
        JPH::RVec3(position.x, position.y, position.z),
        JPH::Quat(rotation.x, rotation.y, rotation.z, rotation.w),
        dynamic ? JPH::EMotionType::Dynamic : JPH::EMotionType::Static,
        dynamic ? Layers::kMoving : Layers::kStatic);
    settings.mFriction = 0.6f;
    settings.mRestitution = 0.1f;
    if (dynamic) settings.mMotionQuality = JPH::EMotionQuality::LinearCast;   // no tunneling

    const JPH::BodyID body = m_impl->system.GetBodyInterface().CreateAndAddBody(
        settings, dynamic ? JPH::EActivation::Activate : JPH::EActivation::DontActivate);
    if (body.IsInvalid()) return kNoBody;   // body limit reached
    const BodyId id = body.GetIndexAndSequenceNumber();
    m_impl->previous[id] = {position, rotation};
    return id;
}

void PhysicsWorld::Remove(BodyId id) {
    if (!m_impl || m_impl->previous.erase(id) == 0) return;
    JPH::BodyInterface& bodies = m_impl->system.GetBodyInterface();
    // Wake neighbours first, or a sleeping box could stay floating.
    JPH::AABox bounds = bodies.GetTransformedShape(JPH::BodyID(id)).GetWorldSpaceBounds();
    bounds.ExpandBy(JPH::Vec3::sReplicate(0.1f));
    bodies.RemoveBody(JPH::BodyID(id));
    bodies.DestroyBody(JPH::BodyID(id));
    bodies.ActivateBodiesInAABox(bounds, {}, {});
}

void PhysicsWorld::SetVelocity(BodyId id, glm::vec3 velocity) {
    if (!m_impl || !m_impl->previous.count(id)) return;
    m_impl->system.GetBodyInterface().SetLinearVelocity(JPH::BodyID(id), JPH::Vec3(velocity.x, velocity.y, velocity.z));
}

void PhysicsWorld::SetPose(BodyId id, glm::vec3 position, glm::quat rotation) {
    if (!m_impl || !m_impl->previous.count(id)) return;
    m_impl->system.GetBodyInterface().SetPositionAndRotation(
        JPH::BodyID(id), JPH::RVec3(position.x, position.y, position.z),
        JPH::Quat(rotation.x, rotation.y, rotation.z, rotation.w), JPH::EActivation::Activate);
    m_impl->previous[id] = {position, rotation};
}

void PhysicsWorld::Step(float deltaTime) {
    if (!m_impl) return;
    m_impl->accumulator += deltaTime;
    while (m_impl->accumulator >= Impl::kStep) {
        for (auto& [id, pose] : m_impl->previous) pose = m_impl->Current(id);
        m_impl->system.Update(Impl::kStep, 1, &m_impl->allocator, &m_impl->jobs);
        m_impl->accumulator -= Impl::kStep;
    }
}

void PhysicsWorld::GetPose(BodyId id, glm::vec3& position, glm::quat& rotation) const {
    if (!m_impl) return;
    const auto found = m_impl->previous.find(id);
    if (found == m_impl->previous.end()) return;
    const Pose now = m_impl->Current(id);
    const float alpha = m_impl->accumulator / Impl::kStep;
    position = glm::mix(found->second.position, now.position, alpha);
    rotation = glm::slerp(found->second.rotation, now.rotation, alpha);
}

std::vector<Contact> PhysicsWorld::TakeContacts() {
    std::vector<Contact> result;
    if (!m_impl) return result;
    const std::lock_guard<std::mutex> lock(m_impl->contacts.mutex);
    result.swap(m_impl->contacts.events);
    return result;
}

} // namespace oskoma
