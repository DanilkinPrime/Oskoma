#include "pch.h"

#if defined(FRACTAL_CSHARP)

#include "ScriptGlue.h"
#include "Core/Components.h"
#include "Scene/EntityManager.h"
#include "Events/EventSystem.h"
#include "Core/Log.h"

#if defined(FR_WINDOWS)
	#define FR_SCRIPT_API extern "C" __declspec(dllexport)
#else
	#define FR_SCRIPT_API extern "C" __attribute__((visibility("default")))
#endif

namespace {
	// Layout-compatible with Fractal.ScriptCore.Vector3 (three sequential
	// floats) AND with glm::fvec3, so this can be reinterpret_cast back and
	// forth freely instead of needing a conversion helper for every call.
	struct InteropVec3 { float x, y, z; };

	inline glm::fvec3 ToGlm(const InteropVec3& v) { return glm::fvec3(v.x, v.y, v.z); }
	inline InteropVec3 FromGlm(const glm::fvec3& v) { return InteropVec3{ v.x, v.y, v.z }; }

	inline bool ValidEntity(int entityId) {
		return entityId >= 0 && ECS::Manager.ActiveEntities().count((ECS::EntityID)entityId) > 0;
	}
}

namespace fr::ScriptGlue {
	void EnsureLinked() {}
}

// --- Logging ---

FR_SCRIPT_API void Log_Info(const char* message) { INFO((std::string("[C#] ") + message).c_str()); }
FR_SCRIPT_API void Log_Warn(const char* message) { WARNING((std::string("[C#] ") + message).c_str()); }
FR_SCRIPT_API void Log_Error(const char* message) { FR_ERROR((std::string("[C#] ") + message).c_str()); }

// --- Transform ---

FR_SCRIPT_API void Transform_GetPosition(int entityId, InteropVec3* outPosition) {
	if (!ValidEntity(entityId) || !ECS::Manager.HasComponent<Transform>((ECS::EntityID)entityId)) { *outPosition = {}; return; }
	*outPosition = FromGlm(ECS::Manager.GetComponent<Transform>((ECS::EntityID)entityId).Position);
}

FR_SCRIPT_API void Transform_SetPosition(int entityId, InteropVec3* position) {
	if (!ValidEntity(entityId) || !ECS::Manager.HasComponent<Transform>((ECS::EntityID)entityId)) { return; }
	ECS::Manager.GetComponent<Transform>((ECS::EntityID)entityId).Position = ToGlm(*position);
}

FR_SCRIPT_API void Transform_GetRotation(int entityId, InteropVec3* outRotation) {
	if (!ValidEntity(entityId) || !ECS::Manager.HasComponent<Transform>((ECS::EntityID)entityId)) { *outRotation = {}; return; }
	*outRotation = FromGlm(ECS::Manager.GetComponent<Transform>((ECS::EntityID)entityId).Rotation);
}

FR_SCRIPT_API void Transform_SetRotation(int entityId, InteropVec3* rotation) {
	if (!ValidEntity(entityId) || !ECS::Manager.HasComponent<Transform>((ECS::EntityID)entityId)) { return; }
	ECS::Manager.GetComponent<Transform>((ECS::EntityID)entityId).Rotation = ToGlm(*rotation);
}

FR_SCRIPT_API void Transform_GetScale(int entityId, InteropVec3* outScale) {
	if (!ValidEntity(entityId) || !ECS::Manager.HasComponent<Transform>((ECS::EntityID)entityId)) { *outScale = InteropVec3{ 1,1,1 }; return; }
	*outScale = FromGlm(ECS::Manager.GetComponent<Transform>((ECS::EntityID)entityId).Scale);
}

FR_SCRIPT_API void Transform_SetScale(int entityId, InteropVec3* scale) {
	if (!ValidEntity(entityId) || !ECS::Manager.HasComponent<Transform>((ECS::EntityID)entityId)) { return; }
	ECS::Manager.GetComponent<Transform>((ECS::EntityID)entityId).Scale = ToGlm(*scale);
}

// --- Entity ---

FR_SCRIPT_API unsigned char Entity_HasComponent(int entityId, const char* componentTypeName) {
	if (!ValidEntity(entityId) || !componentTypeName) { return 0; }

	// The ECS's ComponentFactory is type-erased for *construction* but not for
	// a generic "does entity X have the component this name maps to" query, so
	// the built-in component names are matched explicitly here. Add a line for
	// any further component type you want scripts to be able to query.
	const std::string name = componentTypeName;
	const ECS::EntityID e = (ECS::EntityID)entityId;
	if (name == "Transform") return ECS::Manager.HasComponent<Transform>(e);
	if (name == "Camera") return ECS::Manager.HasComponent<Camera>(e);
	if (name == "RigidBody") return ECS::Manager.HasComponent<RigidBody>(e);
	if (name == "MeshRenderer") return ECS::Manager.HasComponent<MeshRenderer>(e);
	if (name == "ModelRenderer") return ECS::Manager.HasComponent<ModelRenderer>(e);
	if (name == "SpriteRenderer") return ECS::Manager.HasComponent<SpriteRenderer>(e);
	if (name == "Point Light") return ECS::Manager.HasComponent<PointLight>(e);
	if (name == "Spot Light") return ECS::Manager.HasComponent<SpotLight>(e);
	if (name == "Directional Light") return ECS::Manager.HasComponent<DirectionalLight>(e);
	return 0;
}

FR_SCRIPT_API int Entity_FindEntityByName(const char* name) {
	if (!name) { return -1; }
	std::string target = name;
	for (ECS::EntityID entity : ECS::Manager.ActiveEntities()) {
		if (ECS::Manager.HasComponent<EntityName>(entity) && ECS::Manager.GetComponent<EntityName>(entity).Value == target) {
			return (int)entity;
		}
	}
	return -1;
}

FR_SCRIPT_API void Entity_Destroy(int entityId) {
	if (ValidEntity(entityId)) { ECS::Manager.DestroyEntity((ECS::EntityID)entityId); }
}

// --- Input ---

FR_SCRIPT_API unsigned char Input_IsKeyDown(int keyCode) { return Events.IsKeyPressed((KeyCode)keyCode) ? 1 : 0; }
FR_SCRIPT_API unsigned char Input_IsMouseButtonDown(int button) { return Events.IsMouseDown((MouseButton)button) ? 1 : 0; }

#endif // FRACTAL_CSHARP
