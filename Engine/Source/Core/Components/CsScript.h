#pragma once

#include "Scene/BaseComponent.h"

// Attaches a managed C# script (see Game/Scripts/*.cs and Game/ScriptCore) to an
// entity. ClassName is the script's fully-qualified managed type name, e.g.
// "Game.PlayerController" - set it from the editor's inspector (ScriptUI) which
// offers every class currently loaded from GameScripts.dll.
//
// This struct only carries data; ScriptSystem (Core/Systems/ScriptSystem.h) is
// what actually creates/updates/destroys the managed instance, in lock-step with
// Engine::StartGame()/StopGame() like every other runtime-only system.
struct CsScript : public ECS::BaseComponent {
	CsScript() = default;
	~CsScript() = default;

	CsScript(std::string className) : ClassName(std::move(className)) {}

	std::string ClassName;
};
