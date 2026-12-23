#include "pch.h"

#if defined(FRACTAL_CSHARP)

#include "ScriptEngine.h"
#include "Core/Log.h"

#include <filesystem>
#include <cstdio>
#include <nethost.h>
#include <hostfxr.h>
#include <coreclr_delegates.h>

#if defined(FR_WINDOWS)
	#include <windows.h>
	using fr_char_t = wchar_t;
	#define FR_STR(s) L##s
#else
	#include <dlfcn.h>
	#include <limits.h>
	#include <unistd.h>
	using fr_char_t = char;
	#define FR_STR(s) s
#endif

namespace {

	hostfxr_initialize_for_runtime_config_fn init_for_config_fptr = nullptr;
	hostfxr_get_runtime_delegate_fn get_delegate_fptr = nullptr;
	hostfxr_close_fn close_fptr = nullptr;
	load_assembly_and_get_function_pointer_fn load_assembly_and_get_function_pointer = nullptr;

	void* LoadNativeLibrary(const fr_char_t* path) {
	#if defined(FR_WINDOWS)
		return (void*)::LoadLibraryW(path);
	#else
		return ::dlopen(path, RTLD_NOW | RTLD_GLOBAL);
	#endif
	}

	void* GetExport(void* lib, const char* name) {
	#if defined(FR_WINDOWS)
		return (void*)::GetProcAddress((HMODULE)lib, name);
	#else
		return ::dlsym(lib, name);
	#endif
	}

	// Directory the running Editor/Runtime executable lives in (NOT the current
	// working directory, which this project otherwise resolves relative-paths
	// against for Resource/, inconsistently - scripting needs to be reliable
	// regardless of where the process was launched from).
	std::filesystem::path GetExecutableDir() {
	#if defined(FR_WINDOWS)
		wchar_t buffer[MAX_PATH];
		DWORD len = ::GetModuleFileNameW(nullptr, buffer, MAX_PATH);
		return std::filesystem::path(std::wstring(buffer, len)).parent_path();
	#else
		char buffer[PATH_MAX];
		ssize_t len = ::readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
		if (len <= 0) { return std::filesystem::current_path(); }
		buffer[len] = '\0';
		return std::filesystem::path(buffer).parent_path();
	#endif
	}

	bool LoadHostfxr() {
		fr_char_t buffer[2048];
		size_t bufferSize = sizeof(buffer) / sizeof(fr_char_t);
		int rc = get_hostfxr_path(buffer, &bufferSize, nullptr);
		if (rc != 0) {
			FR_ERROR((std::string("[ScriptEngine] Could not locate hostfxr - is a .NET 8 runtime installed? (rc=") + std::to_string(rc) + ")").c_str());
			return false;
		}

		void* lib = LoadNativeLibrary(buffer);
		if (!lib) {
			FR_ERROR("[ScriptEngine] Failed to load hostfxr library");
			return false;
		}

		init_for_config_fptr = (hostfxr_initialize_for_runtime_config_fn)GetExport(lib, "hostfxr_initialize_for_runtime_config");
		get_delegate_fptr = (hostfxr_get_runtime_delegate_fn)GetExport(lib, "hostfxr_get_runtime_delegate");
		close_fptr = (hostfxr_close_fn)GetExport(lib, "hostfxr_close");

		return init_for_config_fptr && get_delegate_fptr && close_fptr;
	}

	// Initializes the CoreCLR runtime from ScriptCore's own .runtimeconfig.json
	// and returns the "load any assembly & get an unmanaged function pointer
	// into it" delegate - the only entry point native code needs from then on.
	load_assembly_and_get_function_pointer_fn InitializeClrAndGetLoader(const std::filesystem::path& runtimeConfigPath) {
	#if defined(FR_WINDOWS)
		std::wstring configStr = runtimeConfigPath.wstring();
	#else
		std::string configStr = runtimeConfigPath.string();
	#endif

		hostfxr_handle ctx = nullptr;
		int rc = init_for_config_fptr(configStr.c_str(), nullptr, &ctx);
		if (rc != 0 || ctx == nullptr) {
			FR_ERROR((std::string("[ScriptEngine] hostfxr_initialize_for_runtime_config failed (rc=") + std::to_string(rc) + ") for " + runtimeConfigPath.string()).c_str());
			if (ctx) { close_fptr(ctx); }
			return nullptr;
		}

		void* loaderFn = nullptr;
		rc = get_delegate_fptr(ctx, hdt_load_assembly_and_get_function_pointer, &loaderFn);
		close_fptr(ctx);

		if (rc != 0 || loaderFn == nullptr) {
			FR_ERROR((std::string("[ScriptEngine] hostfxr_get_runtime_delegate failed (rc=") + std::to_string(rc) + ")").c_str());
			return nullptr;
		}
		return (load_assembly_and_get_function_pointer_fn)loaderFn;
	}

	// --- Managed-side delegate signatures. These MUST exactly match the
	// [UnmanagedCallersOnly] methods in Game/ScriptCore/ScriptEngine.cs. ---
	using Initialize_fn          = void(*)();
	using LoadGameAssembly_fn    = unsigned char(*)(const char*);
	using UnloadGameAssembly_fn  = void(*)();
	using HasScriptClass_fn      = unsigned char(*)(const char*);
	using GetScriptClassNames_fn = const char*(*)();
	using FreeString_fn          = void(*)(const char*);
	using CreateInstance_fn      = unsigned char(*)(int, const char*);
	using OnCreateEntity_fn      = void(*)(int);
	using OnUpdateEntity_fn      = void(*)(int, float);
	using OnDestroyEntity_fn     = void(*)(int);

	const fr_char_t* kEngineTypeName = FR_STR("Fractal.ScriptCore.ScriptEngine, FractalScriptCore");

	void* GetManagedFunctionPointer(const std::filesystem::path& scriptCoreDll, const fr_char_t* methodName) {
	#if defined(FR_WINDOWS)
		std::wstring dllStr = scriptCoreDll.wstring();
	#else
		std::string dllStr = scriptCoreDll.string();
	#endif
		void* fn = nullptr;
		int rc = load_assembly_and_get_function_pointer(dllStr.c_str(), kEngineTypeName, methodName, UNMANAGEDCALLERSONLY_METHOD, nullptr, &fn);
		if (rc != 0 || fn == nullptr) {
			FR_ERROR((std::string("[ScriptEngine] Failed to resolve managed entry point (rc=") + std::to_string(rc) + ")").c_str());
			return nullptr;
		}
		return fn;
	}
}

namespace fr {

	bool ScriptEngine::Init() {
		available = false;

		std::filesystem::path scriptsDir = GetExecutableDir() / "Scripts";
		std::filesystem::path scriptCoreDir = scriptsDir / "ScriptCore";
		std::filesystem::path runtimeConfig = scriptCoreDir / "FractalScriptCore.runtimeconfig.json";
		std::filesystem::path scriptCoreDll = scriptCoreDir / "FractalScriptCore.dll";

		if (!std::filesystem::exists(runtimeConfig) || !std::filesystem::exists(scriptCoreDll)) {
			WARNING((std::string("[ScriptEngine] FractalScriptCore not found next to the executable (expected ") + scriptCoreDir.string() +
				"). C# scripting is disabled for this run - build Game/ScriptCore (see Game/README.md) and relaunch.").c_str());
			return false;
		}

		if (!LoadHostfxr()) { return false; }

		load_assembly_and_get_function_pointer = InitializeClrAndGetLoader(runtimeConfig);
		if (!load_assembly_and_get_function_pointer) { return false; }

		fn_LoadGameAssembly = GetManagedFunctionPointer(scriptCoreDll, FR_STR("LoadGameAssembly"));
		fn_UnloadGameAssembly = GetManagedFunctionPointer(scriptCoreDll, FR_STR("UnloadGameAssembly"));
		fn_HasScriptClass = GetManagedFunctionPointer(scriptCoreDll, FR_STR("HasScriptClass"));
		fn_GetScriptClassNames = GetManagedFunctionPointer(scriptCoreDll, FR_STR("GetScriptClassNames"));
		fn_FreeString = GetManagedFunctionPointer(scriptCoreDll, FR_STR("FreeString"));
		fn_CreateInstance = GetManagedFunctionPointer(scriptCoreDll, FR_STR("CreateInstance"));
		fn_OnCreateEntity = GetManagedFunctionPointer(scriptCoreDll, FR_STR("OnCreateEntity"));
		fn_OnUpdateEntity = GetManagedFunctionPointer(scriptCoreDll, FR_STR("OnUpdateEntity"));
		fn_OnDestroyEntity = GetManagedFunctionPointer(scriptCoreDll, FR_STR("OnDestroyEntity"));

		void* fn_Initialize = GetManagedFunctionPointer(scriptCoreDll, FR_STR("Initialize"));
		if (!fn_Initialize || !fn_LoadGameAssembly || !fn_UnloadGameAssembly || !fn_CreateInstance ||
			!fn_OnCreateEntity || !fn_OnUpdateEntity || !fn_OnDestroyEntity || !fn_HasScriptClass ||
			!fn_GetScriptClassNames || !fn_FreeString) {
			FR_ERROR("[ScriptEngine] One or more managed entry points failed to resolve; scripting disabled.");
			return false;
		}

		((Initialize_fn)fn_Initialize)();

		available = true;
		INFO("[ScriptEngine] C# scripting ready (FractalScriptCore loaded).");

		// Load the user's compiled scripts, if a build is already present.
		std::filesystem::path gameDll = scriptsDir / "Game" / "GameScripts.dll";
		if (std::filesystem::exists(gameDll)) {
			LoadGameAssembly(gameDll.string());
		}
		else {
			WARNING((std::string("[ScriptEngine] ") + gameDll.string() + " not found yet - add script components once Game/Scripts has been built.").c_str());
		}

		return true;
	}

	void ScriptEngine::Shutdown() {
		if (!available) { return; }
		UnloadGameAssembly();
		available = false;
		// Deliberately not calling hostfxr_close for the delegate-fetch context
		// again (already closed in InitializeClrAndGetLoader) and the CLR itself
		// does not support being torn down and reinitialized in-process, so we
		// simply stop calling into it; the process exiting cleans it up.
	}

	bool ScriptEngine::ReloadGameAssembly() {
		if (gameAssemblyPath.empty()) {
			WARNING("[ScriptEngine] No previously loaded game assembly to reload.");
			return false;
		}
		return LoadGameAssembly(gameAssemblyPath);
	}

	bool ScriptEngine::LoadGameAssembly(const std::string& assemblyPath) {
		if (!available) { return false; }
		auto fn = (LoadGameAssembly_fn)fn_LoadGameAssembly;
		bool ok = fn(assemblyPath.c_str()) != 0;
		if (ok) {
			gameAssemblyPath = assemblyPath;
			INFO((std::string("[ScriptEngine] Loaded game scripts: ") + assemblyPath).c_str());
		}
		else {
			FR_ERROR((std::string("[ScriptEngine] Failed to load game scripts: ") + assemblyPath + " (see console output above for the managed exception)").c_str());
		}
		return ok;
	}

	void ScriptEngine::UnloadGameAssembly() {
		if (!available) { return; }
		((UnloadGameAssembly_fn)fn_UnloadGameAssembly)();
	}

	std::filesystem::path ScriptEngine::GameSourceDir() const {
		return (GetExecutableDir() / ".." / "Game" / "Scripts").lexically_normal();
	}

	bool ScriptEngine::BuildGameScripts(std::string& output) {
		output.clear();
		const std::filesystem::path projectFile = GameSourceDir() / "GameScripts.csproj";
		if (!std::filesystem::exists(projectFile)) {
			output = "GameScripts.csproj not found at " + projectFile.string();
			return false;
		}

		const std::filesystem::path outDir = GetExecutableDir() / "Scripts" / "Game";
		const std::string command = "dotnet build \"" + projectFile.string() + "\" -c Release -o \"" + outDir.string() +
			"\" --nologo -v q 2>&1";

	#if defined(FR_WINDOWS)
		FILE* pipe = _popen(command.c_str(), "r");
	#else
		FILE* pipe = popen(command.c_str(), "r");
	#endif
		if (!pipe) {
			output = "Could not start 'dotnet' - is the .NET 8 SDK installed and on PATH?";
			return false;
		}

		char buffer[512];
		while (fgets(buffer, sizeof(buffer), pipe)) { output += buffer; }

	#if defined(FR_WINDOWS)
		const int exitCode = _pclose(pipe);
	#else
		const int exitCode = pclose(pipe);
	#endif
		return exitCode == 0;
	}

	bool ScriptEngine::HasScriptClass(const std::string& className) const {
		if (!available) { return false; }
		return ((HasScriptClass_fn)fn_HasScriptClass)(className.c_str()) != 0;
	}

	std::vector<std::string> ScriptEngine::GetScriptClassNames() const {
		std::vector<std::string> result;
		if (!available) { return result; }

		const char* raw = ((GetScriptClassNames_fn)fn_GetScriptClassNames)();
		if (raw) {
			std::string joined(raw);
			((FreeString_fn)fn_FreeString)(raw);

			size_t start = 0;
			while (start <= joined.size()) {
				size_t end = joined.find('\n', start);
				if (end == std::string::npos) { end = joined.size(); }
				if (end > start) { result.push_back(joined.substr(start, end - start)); }
				start = end + 1;
			}
		}
		return result;
	}

	bool ScriptEngine::CreateScriptInstance(ECS::EntityID entity, const std::string& className) {
		if (!available) { return false; }
		return ((CreateInstance_fn)fn_CreateInstance)((int)entity, className.c_str()) != 0;
	}

	void ScriptEngine::OnCreateEntity(ECS::EntityID entity) {
		if (!available) { return; }
		((OnCreateEntity_fn)fn_OnCreateEntity)((int)entity);
	}

	void ScriptEngine::OnUpdateEntity(ECS::EntityID entity, float deltaTime) {
		if (!available) { return; }
		((OnUpdateEntity_fn)fn_OnUpdateEntity)((int)entity, deltaTime);
	}

	void ScriptEngine::OnDestroyEntity(ECS::EntityID entity) {
		if (!available) { return; }
		((OnDestroyEntity_fn)fn_OnDestroyEntity)((int)entity);
	}
}

#endif // FRACTAL_CSHARP
