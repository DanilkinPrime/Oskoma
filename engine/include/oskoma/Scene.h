#pragma once
#include "oskoma/Camera.h"
#include "oskoma/Environment.h"
#include "oskoma/GameObject.h"
#include "oskoma/Light.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

namespace oskoma {

// Owns the objects, saves and loads them, and runs their physics.
class Scene {
public:
    Light light;
    Sky sky;
    Fog fog;
    Shadows shadows;
    PostProcessSettings post;
    Camera3D camera;
    Camera2D camera2D;

    std::function<void(GameObject&, GameObject&, float speed)> onImpact;
    std::function<void(GameObject&, GameObject&)> onTrigger;   // something entered a trigger
    // Collider box of an object before scaling; 1 x 1 x 1 if not set.
    std::function<glm::vec3(const GameObject&)> colliderSize;

    template <class T = GameObject, class... Args>
    T& Spawn(Args&&... args) {
        static_assert(std::is_base_of_v<GameObject, T>, "T must derive from GameObject");
        auto object = std::make_unique<T>(std::forward<Args>(args)...);
        T& reference = *object;
        reference.m_id = m_nextId++;
        m_ids[reference.m_id] = &reference;
        m_objects.push_back(std::move(object));
        return reference;
    }
    GameObject& Duplicate(const GameObject& source);
    GameObject* Find(std::uint64_t id) const;   // nullptr if gone
    GameObject* Find(const std::string& name) const;
    template <class F>
    void ForEach(F&& function) {
        for (size_t i = 0; i < m_objects.size(); ++i)
            if (!m_objects[i]->IsDestroyed()) function(*m_objects[i]);
    }
    void RemoveDestroyed();
    // Changes the order in the list (and so the draw order of UI) by `delta` places.
    void Move(const GameObject& object, int delta);
    void Clear();

    // Physics exists only between Start and Stop (the editor's Play mode).
    bool Start();
    void Stop();
    bool IsRunning() const { return m_running; }
    void AddBody(GameObject& object);   // for objects spawned while running
    // Physics. These do nothing for objects without a body.
    glm::vec3 Velocity(const GameObject& object) const;
    void SetVelocity(GameObject& object, glm::vec3 velocity);
    glm::vec3 AngularVelocity(const GameObject& object) const;
    void SetAngularVelocity(GameObject& object, glm::vec3 radiansPerSecond);
    void AddImpulse(GameObject& object, glm::vec3 impulse);
    // Returns the object hit, or nullptr. Works only while running.
    GameObject* Raycast(glm::vec3 origin, glm::vec3 direction, float maxDistance, RayHit& hit,
                        const GameObject* ignore = nullptr) const;
    // Teleport: these move the collider too.
    void SetPosition(GameObject& object, glm::vec3 position);
    void SetRotation(GameObject& object, glm::quat rotation);
    void SetPose(GameObject& object, glm::vec3 position, glm::quat rotation);
    void Update(float deltaTime);

    // JSON. Loading leaves the scene untouched if the text is invalid.
    std::string ToJson(bool includeView = true) const;
    bool FromJson(const std::string& text, std::string* error = nullptr);
    bool Save(const std::filesystem::path& path) const;
    bool Load(const std::filesystem::path& path, std::string* error = nullptr);

private:
    PhysicsWorld m_physics;
    bool m_running = false;
    std::uint64_t m_nextId = 1;
    std::vector<std::unique_ptr<GameObject>> m_objects;
    std::unordered_map<BodyId, GameObject*> m_bodies;
    std::unordered_map<std::uint64_t, GameObject*> m_ids;
};

} // namespace oskoma
