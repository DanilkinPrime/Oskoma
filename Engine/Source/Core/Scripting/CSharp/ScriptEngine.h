#pragma once

#include "pch.h"
#include "Scene/Types.h"
#include <filesystem>

#if defined(FRACTAL_CSHARP)

namespace fr {

	// Embeds the .NET runtime (CoreCLR) via hostfxr and drives the managed
	// Fractal.ScriptCore.ScriptEngine class (Game/ScriptCore/ScriptEngine.cs).
	//
	// Two assemblies are involved:
	//  - FractalScriptCore.dll: engine-authored, loaded once at startup, never
	//    reloaded. Defines ScriptableEntity, Entity, Input, etc and the
	//    [UnmanagedCallersOnly] entry points this class calls into.
	//  - GameScripts.dll: user-authored game scripts (Game/Scripts/*.cs), loaded
	//    into a collectible AssemblyLoadContext so it can be rebuilt and
	//    reloaded on demand (editor "Build & Reload Scripts", or StartGame()
	//    picking up the latest build) without restarting the process.
	//
	// See ScriptGlue.cpp for the reverse direction: native functions exported
	// for the managed side to call back into (Transform access, Input, ...).
	class ScriptEngine {
	public:
		~ScriptEngine() = default;
		ScriptEngine(const ScriptEngine&) = delete;
		ScriptEngine& operator=(const ScriptEngine&) = delete;

		static ScriptEngine& Ref() {
			static ScriptEngine reference;
			return reference;
		}

		// Starts the CoreCLR host and loads FractalScriptCore.dll. Call once at
		// engine startup. Safe to call when the required files are missing or the
		// .NET runtime is not installed - scripting is then simply unavailable and
		// every other method below becomes a no-op, so the rest of the engine
		// keeps working without it.
		bool Init();
		void Shutdown();

		inline bool IsAvailable() const { return available; }

		// (Re)compiles & reloads Game/Scripts/GameScripts.dll from the last known
		// path. Used by the editor's "Build & Reload Scripts" and by StartGame().
		bool ReloadGameAssembly();
		bool LoadGameAssembly(const std::string& assemblyPath);
		void UnloadGameAssembly();

		// Directory with the editable C# sources (<repo>/Game/Scripts), resolved from
		// the executable location (Bin/ sits next to Game/ in the repo layout).
		std::filesystem::path GameSourceDir() const;

		// Runs `dotnet build` on Game/Scripts/GameScripts.csproj into Bin/Scripts/Game
		// and returns the compiler output in 'output'. Does NOT reload; follow with
		// ReloadGameAssembly() on success. Blocking - the editor calls it on click.
		bool BuildGameScripts(std::string& output);

		bool HasScriptClass(const std::string& className) const;
		std::vector<std::string> GetScriptClassNames() const;

		bool CreateScriptInstance(ECS::EntityID entity, const std::string& className);
		void OnCreateEntity(ECS::EntityID entity);
		void OnUpdateEntity(ECS::EntityID entity, float deltaTime);
		void OnDestroyEntity(ECS::EntityID entity);

	private:
		ScriptEngine() = default;

		bool available = false;
		std::string gameAssemblyPath;

		// Managed function pointers, resolved once in Init() via
		// hostfxr's load_assembly_and_get_function_pointer. See ScriptEngine.cpp
		// for the exact delegate signatures (they must mirror the
		// [UnmanagedCallersOnly] methods in Game/ScriptCore/ScriptEngine.cs).
		void* fn_LoadGameAssembly = nullptr;
		void* fn_UnloadGameAssembly = nullptr;
		void* fn_HasScriptClass = nullptr;
		void* fn_GetScriptClassNames = nullptr;
		void* fn_FreeString = nullptr;
		void* fn_CreateInstance = nullptr;
		void* fn_OnCreateEntity = nullptr;
		void* fn_OnUpdateEntity = nullptr;
		void* fn_OnDestroyEntity = nullptr;
	};

	static ScriptEngine& Scripting = ScriptEngine::Ref();
}

#endif // FRACTAL_CSHARP
