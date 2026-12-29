#include "oskoma/ScriptEngine.h"
#include "oskoma/Input.h"
#include "oskoma/Scene.h"

#include <nethost.h>
#include <hostfxr.h>
#include <coreclr_delegates.h>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#define OSKOMA_STR(s) L##s
#else
#include <dlfcn.h>
#define OSKOMA_STR(s) s
#endif

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <future>
#include <sstream>
#include <string>
#include <system_error>
#include <type_traits>
#include <unordered_set>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

namespace oskoma {
namespace {

std::vector<Scene*> s_scenes;   // used by the internal calls below

GameObject* FindObject(std::uint64_t id, Scene** owner = nullptr) {
    for (Scene* scene : s_scenes)
        if (GameObject* object = scene->Find(id)) {
            if (owner) *owner = scene;
            return object;
        }
    return nullptr;
}

// ---- Internal calls: C# -> C++ ------------------------------------------------
// The order must match NativeApi in managed/Oskoma.ScriptCore/Native.cs.
void Log(const char* message) { std::printf("[C#] %s\n", message); std::fflush(stdout); }
int IsKeyDown(int key)     { return Input::IsKeyDown(key); }
int WasKeyPressed(int key) { return Input::WasKeyPressed(key); }
int Exists(std::uint64_t id) { return FindObject(id) != nullptr; }

std::uint64_t FindByName(const char* name) {
    for (Scene* scene : s_scenes)
        if (GameObject* object = scene->Find(std::string(name))) return object->Id();
    return 0;
}
void GetPosition(std::uint64_t id, glm::vec3* out) {
    const GameObject* object = FindObject(id);
    *out = object ? object->transform.position : glm::vec3(0.0f);
}
void SetPosition(std::uint64_t id, const glm::vec3* value) {
    Scene* scene = nullptr;
    if (GameObject* object = FindObject(id, &scene)) scene->SetPose(*object, *value, object->transform.rotation);
}
void Rotate(std::uint64_t id, const glm::vec3* axis, float degrees) {
    Scene* scene = nullptr;
    GameObject* object = FindObject(id, &scene);
    if (!object || glm::length(*axis) == 0.0f) return;
    const glm::quat turn = glm::angleAxis(glm::radians(degrees), glm::normalize(*axis));
    scene->SetPose(*object, object->transform.position, turn * object->transform.rotation);
}
void DestroyObject(std::uint64_t id) {
    if (GameObject* object = FindObject(id)) object->Destroy();
}

struct NativeApi {
    decltype(&Log) log = &Log;
    decltype(&IsKeyDown) isKeyDown = &IsKeyDown;
    decltype(&WasKeyPressed) wasKeyPressed = &WasKeyPressed;
    decltype(&Exists) exists = &Exists;
    decltype(&FindByName) findByName = &FindByName;
    decltype(&GetPosition) getPosition = &GetPosition;
    decltype(&SetPosition) setPosition = &SetPosition;
    decltype(&Rotate) rotate = &Rotate;
    decltype(&DestroyObject) destroy = &DestroyObject;
};

// ---- Entry points: C++ -> C# ---------------------------------------------------
struct Managed {
    void (CORECLR_DELEGATE_CALLTYPE* init)(const NativeApi*) = nullptr;
    int (CORECLR_DELEGATE_CALLTYPE* load)(const char*) = nullptr;
    void (CORECLR_DELEGATE_CALLTYPE* unload)() = nullptr;
    void (CORECLR_DELEGATE_CALLTYPE* create)(std::uint64_t, const char*) = nullptr;
    void (CORECLR_DELEGATE_CALLTYPE* update)(float) = nullptr;
    int (CORECLR_DELEGATE_CALLTYPE* call)(const char*, const char*) = nullptr;
    void (CORECLR_DELEGATE_CALLTYPE* clear)() = nullptr;
    int (CORECLR_DELEGATE_CALLTYPE* list)(char*, int) = nullptr;
};

void* LoadLib(const char_t* path) {
#ifdef _WIN32
    return reinterpret_cast<void*>(::LoadLibraryW(path));
#else
    return ::dlopen(path, RTLD_NOW | RTLD_LOCAL);
#endif
}
template <class F>
F Symbol(void* library, const char* name) {
#ifdef _WIN32
    return reinterpret_cast<F>(::GetProcAddress(static_cast<HMODULE>(library), name));
#else
    return reinterpret_cast<F>(::dlsym(library, name));
#endif
}

// Starts CoreCLR and returns the function that resolves managed methods.
load_assembly_and_get_function_pointer_fn StartRuntime(const fs::path& runtimeConfig) {
    char_t path[4096];
    size_t size = sizeof(path) / sizeof(char_t);
    if (get_hostfxr_path(path, &size, nullptr) != 0) return nullptr;
    void* library = LoadLib(path);
    if (!library) return nullptr;

    auto initialize = Symbol<hostfxr_initialize_for_runtime_config_fn>(library, "hostfxr_initialize_for_runtime_config");
    auto getDelegate = Symbol<hostfxr_get_runtime_delegate_fn>(library, "hostfxr_get_runtime_delegate");
    auto close = Symbol<hostfxr_close_fn>(library, "hostfxr_close");
    if (!initialize || !getDelegate || !close) return nullptr;

    hostfxr_handle context = nullptr;
    const int result = initialize(runtimeConfig.c_str(), nullptr, &context);
    void* function = nullptr;
    if (result >= 0 && result <= 2 && context)
        getDelegate(context, hdt_load_assembly_and_get_function_pointer, &function);
    if (context) close(context);
    return reinterpret_cast<load_assembly_and_get_function_pointer_fn>(function);
}

// Newest .cs / .csproj write time, skipping build output.
fs::file_time_type SourceStamp(const fs::path& folder, size_t& count) {
    // Not {}: the file clock's epoch can be later than every real file time.
    auto newest = fs::file_time_type::min();
    count = 0;
    std::error_code error;
    fs::recursive_directory_iterator it(folder, error), end;
    for (; !error && it != end; it.increment(error)) {
        const fs::path name = it->path().filename();
        if (name == "obj" || name == "bin") { it.disable_recursion_pending(); continue; }
        if (name.extension() != ".cs" && name.extension() != ".csproj") continue;
        std::error_code timeError;
        const auto time = it->last_write_time(timeError);
        if (timeError) continue;   // an editor may be replacing the file
        newest = std::max(newest, time);
        ++count;
    }
    return newest;
}

} // namespace

struct ScriptEngine::Impl {
    ScriptConfig config;
    Managed managed;
    bool ready = false;
    bool loaded = false;
    bool watch = false;
    std::unordered_set<std::uint64_t> created;
    fs::file_time_type stamp{};
    size_t fileCount = 0;
    float pollTimer = 0.0f;
    std::future<int> build;
    std::vector<std::string> names;

    void StartBuild() {
        // Source files changed from now on trigger another build.
        stamp = SourceStamp(config.project.parent_path(), fileCount);
        const std::string out = config.binaries.string();
        const std::string command = "dotnet build \"" + config.project.string() + "\" -c Release -o \"" + out
                                  + "\" \"-p:ScriptCoreDir=" + out + "\" --nologo -v:q";
        std::printf("[Scripts] Compiling...\n");
        std::fflush(stdout);
        build = std::async(std::launch::async, [command] { return std::system(command.c_str()); });
    }

    bool Load() {
        const std::string dll = (config.binaries / "Game.dll").u8string();
        if (!managed.load(dll.c_str())) return false;
        loaded = true;
        created.clear();   // every script gets a fresh instance and OnCreate

        std::vector<char> buffer(16 * 1024, '\0');
        managed.list(buffer.data(), static_cast<int>(buffer.size()));
        names.clear();
        std::istringstream lines(buffer.data());
        for (std::string line; std::getline(lines, line);) names.push_back(line);
        return true;
    }
};

ScriptEngine::ScriptEngine() : m_impl(std::make_unique<Impl>()) {}
ScriptEngine::~ScriptEngine() { Shutdown(); }

void ScriptEngine::AddScene(Scene& scene) { s_scenes.push_back(&scene); }

bool ScriptEngine::Init(const ScriptConfig& config) {
    Impl& s = *m_impl;
    s.config.binaries = fs::absolute(config.binaries);
    s.config.project = config.project;

    const fs::path core = s.config.binaries / "Oskoma.ScriptCore.dll";
    const fs::path runtimeConfig = s.config.binaries / "Oskoma.ScriptCore.runtimeconfig.json";
    std::error_code error;
    if (!fs::exists(core, error) || !fs::exists(runtimeConfig, error)) {
        std::fprintf(stderr, "[Scripts] Missing files in %s\n", s.config.binaries.string().c_str());
        return false;
    }
    const auto resolve = StartRuntime(runtimeConfig);
    if (!resolve) {
        std::fprintf(stderr, "[Scripts] Cannot start .NET. Is the .NET 10 runtime installed?\n");
        return false;
    }

    auto bind = [&](auto& function, const char_t* name) {
        void* pointer = nullptr;
        const int result = resolve(core.c_str(), OSKOMA_STR("Oskoma.ScriptHost, Oskoma.ScriptCore"), name,
                                   UNMANAGEDCALLERSONLY_METHOD, nullptr, &pointer);
        function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(pointer);
        return result == 0 && pointer;
    };
    Managed& m = s.managed;
    if (!bind(m.init, OSKOMA_STR("Init")) || !bind(m.load, OSKOMA_STR("Load"))
        || !bind(m.unload, OSKOMA_STR("Unload")) || !bind(m.create, OSKOMA_STR("Create"))
        || !bind(m.update, OSKOMA_STR("Update")) || !bind(m.call, OSKOMA_STR("Call"))
        || !bind(m.clear, OSKOMA_STR("Clear")) || !bind(m.list, OSKOMA_STR("ListScripts"))) {
        std::fprintf(stderr, "[Scripts] Oskoma.ScriptCore.dll does not match the engine\n");
        return false;
    }
    const NativeApi api;
    m.init(&api);   // C# copies the table
    s.ready = true;

    s.watch = !s.config.project.empty() && fs::exists(s.config.project, error);
    if (s.watch) s.stamp = SourceStamp(s.config.project.parent_path(), s.fileCount);

    const fs::path game = s.config.binaries / "Game.dll";
    if (fs::exists(game, error) && s.Load() && onLoaded) onLoaded();
    // Sources edited while the engine was closed.
    if (s.watch && (!s.loaded || fs::last_write_time(game, error) < s.stamp)) s.StartBuild();
    return true;
}

void ScriptEngine::Update(float deltaTime, bool running) {
    Impl& s = *m_impl;
    if (!s.ready) return;

    if (s.build.valid() && s.build.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        if (s.build.get() != 0) {
            std::fprintf(stderr, "[Scripts] Build failed, keeping the previous code\n");
        } else if (s.Load()) {   // between frames, so no script is running
            std::printf("[Scripts] Reloaded\n");
            std::fflush(stdout);
            if (onLoaded) onLoaded();
        }
    }

    s.pollTimer += deltaTime;
    if (s.watch && !s.build.valid() && s.pollTimer >= 0.5f) {
        s.pollTimer = 0.0f;
        size_t count = 0;
        const auto stamp = SourceStamp(s.config.project.parent_path(), count);
        if (stamp != s.stamp || count != s.fileCount) s.StartBuild();
    }

    if (!s.loaded || !running) return;
    for (Scene* scene : s_scenes)
        scene->ForEach([&](GameObject& object) {
            if (!object.script.empty() && s.created.insert(object.Id()).second)
                s.managed.create(object.Id(), object.script.c_str());   // calls OnCreate
        });
    s.managed.update(deltaTime);                                        // calls OnUpdate
}

void ScriptEngine::ResetScripts() {
    if (m_impl->ready) m_impl->managed.clear();
    m_impl->created.clear();
}

const std::vector<std::string>& ScriptEngine::ScriptNames() const { return m_impl->names; }

bool ScriptEngine::Call(const char* typeName, const char* methodName) {
    return m_impl->loaded && m_impl->managed.call(typeName, methodName) != 0;
}

void ScriptEngine::Shutdown() {
    Impl& s = *m_impl;
    if (s.build.valid()) s.build.wait();
    if (s.ready) s.managed.unload();   // CoreCLR itself stays until the process exits
    s.ready = s.loaded = false;
    s_scenes.clear();
}

} // namespace oskoma
