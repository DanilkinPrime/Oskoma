#pragma once

#if defined(FRACTAL_CSHARP)

#include "Scene/BaseSystem.h"
#include "Scene/EntityManager.h"
#include "Core/Components/CsScript.h"
#include "Core/Scripting/CSharp/ScriptEngine.h"
#include "Core/Timer/Timer.h"
#include "Core/Log.h"

// Runtime-only system (added via AddRuntimeSystem, like CameraSystem and
// PhysicsSystem): Engine::StartGame()/StopGame() activate and deactivate it
// automatically, so entering/leaving Play mode in the editor is exactly what
// creates and destroys every CsScript instance.
class ScriptSystem : public ECS::BaseSystem {
public:
	ScriptSystem() {
		AddComponentSignature<CsScript>();
	}

	void Start() override {
		const std::set<ECS::EntityID> snapshot = entities;
		for (auto entity : snapshot) {
			CreateAndStartInstance(entity);
		}
	}

	void Update() override {
		float dt = fr::Timer.DeltaTime();
		// Scripts may destroy entities (Entity.Destroy()) mid-update, which erases
		// from 'entities' - iterate a copy so the loop stays valid.
		const std::set<ECS::EntityID> snapshot = entities;
		for (auto entity : snapshot) {
			if (!HasEntity(entity)) { continue; }
			fr::Scripting.OnUpdateEntity(entity, dt);
		}
	}

	void Stop() override {
		const std::set<ECS::EntityID> snapshot = entities;
		for (auto entity : snapshot) {
			fr::Scripting.OnDestroyEntity(entity);
		}
	}

private:
	void CreateAndStartInstance(ECS::EntityID entity) {
		const std::string& className = ECS::Manager.GetComponent<CsScript>(entity).ClassName;
		if (className.empty()) { return; }

		if (!fr::Scripting.CreateScriptInstance(entity, className)) {
			WARNING((std::string("[ScriptSystem] Could not create script '") + className + "' on entity " + std::to_string(entity) +
				" - check the class name matches a type in GameScripts.dll exactly (including namespace).").c_str());
			return;
		}
		fr::Scripting.OnCreateEntity(entity);
	}
};

#endif // FRACTAL_CSHARP
