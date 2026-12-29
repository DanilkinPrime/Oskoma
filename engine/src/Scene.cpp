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
    if (!m_running || object.physics == PhysicsType::None || object.m_body != kNoBody) return;
    const Transform& t = object.transform;
    const glm::vec3 size = glm::abs(t.scale) * (colliderSize ? colliderSize(object) : glm::vec3(1.0f));
    object.m_body = m_physics.AddBox(t.position, t.rotation, size,
        object.physics == PhysicsType::Static ? BodyType::Static : BodyType::Dynamic,
        std::max(object.density, 1.0f));
    if (object.m_body != kNoBody) m_bodies[object.m_body] = &object;
}

void Scene::SetVelocity(GameObject& object, glm::vec3 velocity) {
    m_physics.SetVelocity(object.m_body, velocity);
}

void Scene::SetPose(GameObject& object, glm::vec3 position, glm::quat rotation) {
    object.transform.position = position;
    object.transform.rotation = glm::normalize(rotation);
    if (object.m_body != kNoBody) m_physics.SetPose(object.m_body, position, object.transform.rotation);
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
        a->second->OnCollision(*b->second, contact.speed);
        b->second->OnCollision(*a->second, contact.speed);
        if (onImpact) onImpact(*a->second, *b->second, contact.speed);
    }
    RemoveDestroyed();
}

} // namespace oskoma
