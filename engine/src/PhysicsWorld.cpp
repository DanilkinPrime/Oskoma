#include "oskoma/PhysicsWorld.h"

// Jolt.h must come before any other Jolt header.
#include <Jolt/Jolt.h>

#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Body/BodyFilter.h>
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
                          std::max(speed, 0.0f), a.IsSensor() || b.IsSensor()});
    }
    std::mutex mutex;
    std::vector<Contact> events;
};

struct Pose {
    glm::vec3 position;
    glm::quat rotation;
};

// Rays pass through triggers and skip one chosen body.
class SolidBodies final : public JPH::BodyFilter {
public:
    explicit SolidBodies(JPH::BodyID ignored) : ignored(ignored) {}
    bool ShouldCollide(const JPH::BodyID& id) const override { return id != ignored; }
    bool ShouldCollideLocked(const JPH::Body& body) const override { return !body.IsSensor(); }
    JPH::BodyID ignored;
};

JPH::Vec3 ToJolt(glm::vec3 v) { return JPH::Vec3(v.x, v.y, v.z); }
glm::vec3 ToGlm(JPH::Vec3 v) { return {v.GetX(), v.GetY(), v.GetZ()}; }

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
    std::unordered_map<BodyId, bool> dynamic;
    float accumulator = 0.0f;

    bool Has(BodyId id) const { return previous.count(id) != 0; }
    bool Moves(BodyId id) const {
        const auto found = dynamic.find(id);
        return found != dynamic.end() && found->second;
    }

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

BodyId PhysicsWorld::Add(glm::vec3 position, glm::quat rotation, const BodySettings& body) {
    if (!m_impl) return kNoBody;
    const glm::vec3 half = glm::max(glm::abs(body.size) * 0.5f, glm::vec3(0.01f));
    rotation = glm::normalize(rotation);

    JPH::Ref<JPH::ConvexShape> shape;
    const float round = std::max(half.x, half.z);
    if (body.shape == ShapeType::Sphere) {
        shape = new JPH::SphereShape(std::max({half.x, half.y, half.z}));
    } else if (body.shape == ShapeType::Capsule) {
        // Too short for a cylinder part means it is just a sphere.
        if (half.y > round + 0.001f) shape = new JPH::CapsuleShape(half.y - round, round);
        else shape = new JPH::SphereShape(round);
    } else {
        const float radius = std::min(0.05f, std::min({half.x, half.y, half.z}) * 0.5f);
        shape = new JPH::BoxShape(ToJolt(half), radius);
    }
    shape->SetDensity(std::max(body.density, 1.0f));

    const bool dynamic = body.type == BodyType::Dynamic;
    const bool trigger = body.type == BodyType::Trigger;
    JPH::BodyCreationSettings settings(
        shape, JPH::RVec3(position.x, position.y, position.z),
        JPH::Quat(rotation.x, rotation.y, rotation.z, rotation.w),
        dynamic ? JPH::EMotionType::Dynamic : trigger ? JPH::EMotionType::Kinematic : JPH::EMotionType::Static,
        dynamic || trigger ? Layers::kMoving : Layers::kStatic);
    if (trigger) {
        // Kinematic and always awake, so a body resting inside does not "enter" twice.
        settings.mIsSensor = true;
        settings.mAllowSleeping = false;
    }
    settings.mFriction = 0.6f;
    settings.mRestitution = glm::clamp(body.restitution, 0.0f, 1.0f);
    if (dynamic) settings.mMotionQuality = JPH::EMotionQuality::LinearCast;   // no tunneling
    if (dynamic && body.lockRotation)
        settings.mAllowedDOFs = JPH::EAllowedDOFs::TranslationX | JPH::EAllowedDOFs::TranslationY
                              | JPH::EAllowedDOFs::TranslationZ;

    const JPH::BodyID created = m_impl->system.GetBodyInterface().CreateAndAddBody(
        settings, dynamic || trigger ? JPH::EActivation::Activate : JPH::EActivation::DontActivate);
    if (created.IsInvalid()) return kNoBody;   // body limit reached
    const BodyId id = created.GetIndexAndSequenceNumber();
    m_impl->previous[id] = {position, rotation};
    m_impl->dynamic[id] = dynamic;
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
    m_impl->dynamic.erase(id);
    bodies.ActivateBodiesInAABox(bounds, {}, {});
}

glm::vec3 PhysicsWorld::Velocity(BodyId id) const {
    if (!m_impl || !m_impl->Moves(id)) return glm::vec3(0.0f);
    return ToGlm(m_impl->system.GetBodyInterface().GetLinearVelocity(JPH::BodyID(id)));
}

void PhysicsWorld::SetVelocity(BodyId id, glm::vec3 velocity) {
    if (!m_impl || !m_impl->Moves(id)) return;
    JPH::BodyInterface& bodies = m_impl->system.GetBodyInterface();
    bodies.SetLinearVelocity(JPH::BodyID(id), ToJolt(velocity));
    bodies.ActivateBody(JPH::BodyID(id));
}

glm::vec3 PhysicsWorld::AngularVelocity(BodyId id) const {
    if (!m_impl || !m_impl->Moves(id)) return glm::vec3(0.0f);
    return ToGlm(m_impl->system.GetBodyInterface().GetAngularVelocity(JPH::BodyID(id)));
}

void PhysicsWorld::SetAngularVelocity(BodyId id, glm::vec3 velocity) {
    if (!m_impl || !m_impl->Moves(id)) return;
    JPH::BodyInterface& bodies = m_impl->system.GetBodyInterface();
    bodies.SetAngularVelocity(JPH::BodyID(id), ToJolt(velocity));
    bodies.ActivateBody(JPH::BodyID(id));
}

void PhysicsWorld::AddImpulse(BodyId id, glm::vec3 impulse) {
    if (!m_impl || !m_impl->Moves(id)) return;
    m_impl->system.GetBodyInterface().AddImpulse(JPH::BodyID(id), ToJolt(impulse));
}

void PhysicsWorld::SetPosition(BodyId id, glm::vec3 position) {
    if (!m_impl || !m_impl->Has(id)) return;
    m_impl->system.GetBodyInterface().SetPosition(
        JPH::BodyID(id), JPH::RVec3(position.x, position.y, position.z), JPH::EActivation::Activate);
    m_impl->previous[id].position = position;
}

void PhysicsWorld::SetRotation(BodyId id, glm::quat rotation) {
    if (!m_impl || !m_impl->Has(id)) return;
    rotation = glm::normalize(rotation);
    m_impl->system.GetBodyInterface().SetRotation(
        JPH::BodyID(id), JPH::Quat(rotation.x, rotation.y, rotation.z, rotation.w), JPH::EActivation::Activate);
    m_impl->previous[id].rotation = rotation;
}

bool PhysicsWorld::Raycast(glm::vec3 origin, glm::vec3 direction, float maxDistance, RayHit& hit,
                           BodyId ignore) const {
    const float length = glm::length(direction);
    if (!m_impl || !(length > 0.0f) || !(maxDistance > 0.0f)) return false;
    const glm::vec3 unit = direction / length;
    const JPH::RRayCast ray(JPH::RVec3(origin.x, origin.y, origin.z), ToJolt(unit * maxDistance));
    JPH::RayCastResult result;
    const SolidBodies filter{JPH::BodyID(ignore)};
    if (!m_impl->system.GetNarrowPhaseQuery().CastRay(ray, result, {}, {}, filter)) return false;

    const JPH::BodyLockRead lock(m_impl->system.GetBodyLockInterface(), result.mBodyID);
    if (!lock.Succeeded()) return false;
    const JPH::RVec3 point = ray.GetPointOnRay(result.mFraction);
    hit.body = result.mBodyID.GetIndexAndSequenceNumber();
    hit.point = {static_cast<float>(point.GetX()), static_cast<float>(point.GetY()), static_cast<float>(point.GetZ())};
    hit.normal = ToGlm(lock.GetBody().GetWorldSpaceSurfaceNormal(result.mSubShapeID2, point));
    hit.distance = result.mFraction * maxDistance;
    return true;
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
