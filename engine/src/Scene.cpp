#include "oskoma/Scene.h"

#include <algorithm>

namespace oskoma {

GameObject& Scene::Duplicate(const GameObject& source) {
    GameObject& copy = Spawn();
    const std::uint64_t id = copy.m_id;
    copy = source;   // plain data only; subclasses are not preserved
    copy.m_id = id;
    copy.m_body = kNoBody;
    return copy;
}

GameObject* Scene::Find(std::uint64_t id) const {
    const auto found = m_ids.find(id);
    return found != m_ids.end() && !found->second->IsDestroyed() ? found->second : nullptr;
}

GameObject* Scene::Find(const std::string& name) const {
    for (const auto& object : m_objects)
        if (object->name == name && !object->IsDestroyed()) return object.get();
    return nullptr;
}

void Scene::RemoveDestroyed() {
    m_objects.erase(std::remove_if(m_objects.begin(), m_objects.end(), [this](const auto& object) {
        if (!object->m_destroyed) return false;
        m_physics.Remove(object->m_body);
        m_bodies.erase(object->m_body);
        m_ids.erase(object->m_id);
        return true;
    }), m_objects.end());
}

void Scene::Move(const GameObject& object, int delta) {
    const int count = static_cast<int>(m_objects.size());
    for (int i = 0; i < count; ++i) {
        if (m_objects[i].get() != &object) continue;
        const int target = std::max(0, std::min(count - 1, i + delta));
        std::swap(m_objects[i], m_objects[target]);
        return;
    }
}

void Scene::Clear() {
    Stop();
    m_objects.clear();
    m_ids.clear();
}

bool Scene::Start() {
    if (m_running) return true;
    if (!m_physics.Init()) return false;
    m_running = true;
    for (auto& object : m_objects) AddBody(*object);
    return true;
}

void Scene::Stop() {
    m_physics.Shutdown();
    m_bodies.clear();
    for (auto& object : m_objects) object->m_body = kNoBody;
    m_running = false;
}

void Scene::AddBody(GameObject& object) {
    if (!m_running || object.physics == PhysicsType::None || object.ui != UiType::None || object.m_body != kNoBody) return;
    const Transform& t = object.transform;
    BodySettings settings;
    settings.shape = object.collider;
    settings.type = object.physics == PhysicsType::Static    ? BodyType::Static
                  : object.physics == PhysicsType::Trigger ? BodyType::Trigger
                                                           : BodyType::Dynamic;
    settings.size = glm::abs(t.scale) * (colliderSize ? colliderSize(object) : glm::vec3(1.0f));
    settings.density = object.density;
    settings.restitution = object.restitution;
    settings.lockRotation = object.lockRotation;
    object.m_body = m_physics.Add(t.position, t.rotation, settings);
    if (object.m_body != kNoBody) m_bodies[object.m_body] = &object;
}

glm::vec3 Scene::Velocity(const GameObject& object) const { return m_physics.Velocity(object.m_body); }
void Scene::SetVelocity(GameObject& object, glm::vec3 velocity) { m_physics.SetVelocity(object.m_body, velocity); }
glm::vec3 Scene::AngularVelocity(const GameObject& object) const { return m_physics.AngularVelocity(object.m_body); }
void Scene::SetAngularVelocity(GameObject& object, glm::vec3 velocity) {
    m_physics.SetAngularVelocity(object.m_body, velocity);
}
void Scene::AddImpulse(GameObject& object, glm::vec3 impulse) { m_physics.AddImpulse(object.m_body, impulse); }

GameObject* Scene::Raycast(glm::vec3 origin, glm::vec3 direction, float maxDistance, RayHit& hit,
                           const GameObject* ignore) const {
    if (!m_physics.Raycast(origin, direction, maxDistance, hit, ignore ? ignore->m_body : kNoBody))
        return nullptr;
    const auto found = m_bodies.find(hit.body);
    return found != m_bodies.end() && !found->second->IsDestroyed() ? found->second : nullptr;
}

void Scene::SetPosition(GameObject& object, glm::vec3 position) {
    object.transform.position = position;
    m_physics.SetPosition(object.m_body, position);
}

void Scene::SetRotation(GameObject& object, glm::quat rotation) {
    object.transform.rotation = glm::normalize(rotation);
    m_physics.SetRotation(object.m_body, object.transform.rotation);
}

void Scene::SetPose(GameObject& object, glm::vec3 position, glm::quat rotation) {
    SetPosition(object, position);
    SetRotation(object, rotation);
}

void Scene::Update(float deltaTime) {
    if (!m_running) return;
    for (size_t i = 0; i < m_objects.size(); ++i)
        if (!m_objects[i]->m_destroyed) m_objects[i]->Update(deltaTime);

    m_physics.Step(deltaTime);
    for (auto& [id, object] : m_bodies)
        m_physics.GetPose(id, object->transform.position, object->transform.rotation);

    for (const Contact& contact : m_physics.TakeContacts()) {
        const auto a = m_bodies.find(contact.a), b = m_bodies.find(contact.b);
        if (a == m_bodies.end() || b == m_bodies.end()) continue;
        if (contact.trigger) {
            if (onTrigger) onTrigger(*a->second, *b->second);
            continue;
        }
        a->second->OnCollision(*b->second, contact.speed);
        b->second->OnCollision(*a->second, contact.speed);
        if (onImpact) onImpact(*a->second, *b->second, contact.speed);
    }
    RemoveDestroyed();
}

} // namespace oskoma
