#include "oskoma/ScriptEngine.h"
#include "oskoma/Input.h"
#include "oskoma/Scene.h"

#include <nlohmann/json.hpp>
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
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <future>
#include <sstream>
#include <string>
#include <system_error>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

namespace oskoma {
namespace {

std::vector<Scene*> s_scenes;   // used by the internal calls below
ScriptEngine* s_engine = nullptr;

GameObject* FindObject(std::uint64_t id, Scene** owner = nullptr) {
    for (Scene* scene : s_scenes)
        if (GameObject* object = scene->Find(id)) {
            if (owner) *owner = scene;
            return object;
        }
    return nullptr;
}

void Emit(const std::string& line) {
    std::printf("%s\n", line.c_str());
    std::fflush(stdout);
    if (s_engine && s_engine->onLog) s_engine->onLog(line);
}

std::string FieldsJson(const GameObject& object) {
    nlohmann::json json = nlohmann::json::object();
    for (const auto& [name, value] : object.fields) {
        auto parsed = nlohmann::json::parse(value, nullptr, false);
        if (!parsed.is_discarded()) json[name] = std::move(parsed);
    }
    return json.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

// ---- Internal calls: C# -> C++ ------------------------------------------------
// The order must match NativeApi in managed/Oskoma.ScriptCore/Native.cs.
void Log(const char* message) { Emit(std::string("[C#] ") + message); }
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
    if (GameObject* object = FindObject(id, &scene)) scene->SetPosition(*object, *value);
}
// Quaternions cross the boundary as x, y, z, w (System.Numerics order).
void GetRotation(std::uint64_t id, float* out) {
    const GameObject* object = FindObject(id);
    const glm::quat q = object ? object->transform.rotation : glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    out[0] = q.x; out[1] = q.y; out[2] = q.z; out[3] = q.w;
}
void SetRotation(std::uint64_t id, const float* value) {
    Scene* scene = nullptr;
    const glm::quat q(value[3], value[0], value[1], value[2]);
    if (glm::dot(q, q) < 1e-6f) return;
    if (GameObject* object = FindObject(id, &scene)) scene->SetRotation(*object, q);
}
void GetScale(std::uint64_t id, glm::vec3* out) {
    const GameObject* object = FindObject(id);
    *out = object ? object->transform.scale : glm::vec3(1.0f);
}
void DestroyObject(std::uint64_t id) {
    if (GameObject* object = FindObject(id)) object->Destroy();
}
void GetVelocity(std::uint64_t id, glm::vec3* out) {
    Scene* scene = nullptr;
    const GameObject* object = FindObject(id, &scene);
    *out = object ? scene->Velocity(*object) : glm::vec3(0.0f);
}
void SetVelocity(std::uint64_t id, const glm::vec3* value) {
    Scene* scene = nullptr;
    if (GameObject* object = FindObject(id, &scene)) scene->SetVelocity(*object, *value);
}
void GetAngularVelocity(std::uint64_t id, glm::vec3* out) {
    Scene* scene = nullptr;
    const GameObject* object = FindObject(id, &scene);
    *out = object ? scene->AngularVelocity(*object) : glm::vec3(0.0f);
}
void SetAngularVelocity(std::uint64_t id, const glm::vec3* value) {
    Scene* scene = nullptr;
    if (GameObject* object = FindObject(id, &scene)) scene->SetAngularVelocity(*object, *value);
}
void AddImpulse(std::uint64_t id, const glm::vec3* value) {
    Scene* scene = nullptr;
    if (GameObject* object = FindObject(id, &scene)) scene->AddImpulse(*object, *value);
}
float GetGlow(std::uint64_t id) {
    const GameObject* object = FindObject(id);
    return object ? object->glow : 0.0f;
}
void SetGlow(std::uint64_t id, float value) {
    if (GameObject* object = FindObject(id)) object->glow = std::max(value, 0.0f);
}
void GetCamera(glm::vec3* position, glm::vec3* forward) {
    const Camera3D camera = s_scenes.empty() ? Camera3D{} : s_scenes.front()->camera;
    *position = camera.position;
    *forward = camera.Forward();
}

void SetCameraPosition(const glm::vec3* position) {
    if (!s_scenes.empty()) s_scenes.front()->camera.position = *position;
}
void CameraLookAt(const glm::vec3* target) {
    if (s_scenes.empty()) return;
    Camera3D& camera = s_scenes.front()->camera;
    const glm::vec3 offset = *target - camera.position;
    if (glm::length(offset) < 1e-4f) return;
    const glm::vec3 d = glm::normalize(offset);
    camera.yaw = glm::degrees(std::atan2(d.z, d.x));
    camera.pitch = glm::clamp(glm::degrees(std::asin(glm::clamp(d.y, -1.0f, 1.0f))), -89.0f, 89.0f);
}
// Returns the length; the buffer is zero terminated and may be truncated.
int GetText(std::uint64_t id, char* buffer, int capacity) {
    const GameObject* object = FindObject(id);
    const std::string text = object ? object->text : std::string();
    if (buffer && capacity > 0) {
        const size_t length = std::min(text.size(), static_cast<size_t>(capacity - 1));
        text.copy(buffer, length);
        buffer[length] = '\0';
    }
    return static_cast<int>(text.size());
}
void SetText(std::uint64_t id, const char* text) {
    if (GameObject* object = FindObject(id)) object->text = text;
}
int GetVisible(std::uint64_t id) {
    const GameObject* object = FindObject(id);
    return object && object->visible;
}
void SetVisible(std::uint64_t id, int visible) {
    if (GameObject* object = FindObject(id)) object->visible = visible != 0;
}
void QuitGame() {
    if (s_engine && s_engine->onQuit) s_engine->onQuit();
}
void LoadSceneByName(const char* name) {
    if (s_engine && s_engine->onLoadScene) s_engine->onLoadScene(name);
}

// A copy of an object, moved to a position. Returns the new id.
std::uint64_t Clone(std::uint64_t id, const glm::vec3* position) {
    Scene* scene = nullptr;
    const GameObject* source = FindObject(id, &scene);
    if (!source) return 0;
    GameObject& copy = scene->Duplicate(*source);
    copy.transform.position = *position;
    scene->AddBody(copy);
    return copy.Id();
}

// Matches the C# NativeRayHit struct.
struct ScriptRayHit {
    std::uint64_t id;
    glm::vec3 point;
    glm::vec3 normal;
    float distance;
};
int Raycast(const glm::vec3* origin, const glm::vec3* direction, float maxDistance, std::uint64_t ignore,
            ScriptRayHit* out) {
    float nearest = maxDistance;
    int found = 0;
    for (Scene* scene : s_scenes) {
        RayHit hit;
        if (GameObject* object = scene->Raycast(*origin, *direction, nearest, hit, scene->Find(ignore))) {
            *out = {object->Id(), hit.point, hit.normal, hit.distance};
            nearest = hit.distance;
            found = 1;
        }
    }
    return found;
}

struct NativeApi {
    decltype(&Log) log = &Log;
    decltype(&IsKeyDown) isKeyDown = &IsKeyDown;
    decltype(&WasKeyPressed) wasKeyPressed = &WasKeyPressed;
    decltype(&Exists) exists = &Exists;
    decltype(&FindByName) findByName = &FindByName;
    decltype(&GetPosition) getPosition = &GetPosition;
    decltype(&SetPosition) setPosition = &SetPosition;
    decltype(&GetRotation) getRotation = &GetRotation;
    decltype(&SetRotation) setRotation = &SetRotation;
    decltype(&GetScale) getScale = &GetScale;
    decltype(&DestroyObject) destroy = &DestroyObject;
    decltype(&GetVelocity) getVelocity = &GetVelocity;
    decltype(&SetVelocity) setVelocity = &SetVelocity;
    decltype(&GetAngularVelocity) getAngularVelocity = &GetAngularVelocity;
    decltype(&SetAngularVelocity) setAngularVelocity = &SetAngularVelocity;
    decltype(&AddImpulse) addImpulse = &AddImpulse;
    decltype(&GetGlow) getGlow = &GetGlow;
    decltype(&SetGlow) setGlow = &SetGlow;
    decltype(&GetCamera) getCamera = &GetCamera;
    decltype(&Raycast) raycast = &Raycast;
    decltype(&SetCameraPosition) setCameraPosition = &SetCameraPosition;
    decltype(&CameraLookAt) cameraLookAt = &CameraLookAt;
    decltype(&GetText) getText = &GetText;
    decltype(&SetText) setText = &SetText;
    decltype(&GetVisible) getVisible = &GetVisible;
    decltype(&SetVisible) setVisible = &SetVisible;
    decltype(&QuitGame) quit = &QuitGame;
    decltype(&LoadSceneByName) loadScene = &LoadSceneByName;
    decltype(&Clone) clone = &Clone;
};

// ---- Entry points: C++ -> C# ---------------------------------------------------
struct Managed {
    void (CORECLR_DELEGATE_CALLTYPE* init)(const NativeApi*) = nullptr;
    int (CORECLR_DELEGATE_CALLTYPE* load)(const char*) = nullptr;
    void (CORECLR_DELEGATE_CALLTYPE* unload)() = nullptr;
    void (CORECLR_DELEGATE_CALLTYPE* create)(std::uint64_t, const char*, const char*) = nullptr;
    void (CORECLR_DELEGATE_CALLTYPE* update)(float) = nullptr;
    int (CORECLR_DELEGATE_CALLTYPE* call)(const char*, const char*) = nullptr;
    void (CORECLR_DELEGATE_CALLTYPE* clear)() = nullptr;
    int (CORECLR_DELEGATE_CALLTYPE* list)(char*, int) = nullptr;
    void (CORECLR_DELEGATE_CALLTYPE* collision)(std::uint64_t, std::uint64_t, float) = nullptr;
    void (CORECLR_DELEGATE_CALLTYPE* click)(std::uint64_t) = nullptr;
    void (CORECLR_DELEGATE_CALLTYPE* trigger)(std::uint64_t, std::uint64_t) = nullptr;
    void (CORECLR_DELEGATE_CALLTYPE* setFields)(std::uint64_t, const char*) = nullptr;
    int (CORECLR_DELEGATE_CALLTYPE* listFields)(const char*, char*, int) = nullptr;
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
load_assembly_and_get_function_pointer_fn StartRuntime(const fs::path& runtimeConfig, const fs::path& dotnet) {
    char_t path[4096];
    size_t size = sizeof(path) / sizeof(char_t);
    // Look in the bundled runtime if there is one, otherwise on the system.
    get_hostfxr_parameters search{sizeof(get_hostfxr_parameters), nullptr, dotnet.c_str()};
    if (get_hostfxr_path(path, &size, dotnet.empty() ? nullptr : &search) != 0) return nullptr;
    void* library = LoadLib(path);
    if (!library) return nullptr;

    auto initialize = Symbol<hostfxr_initialize_for_runtime_config_fn>(library, "hostfxr_initialize_for_runtime_config");
    auto getDelegate = Symbol<hostfxr_get_runtime_delegate_fn>(library, "hostfxr_get_runtime_delegate");
    auto close = Symbol<hostfxr_close_fn>(library, "hostfxr_close");
    if (!initialize || !getDelegate || !close) return nullptr;

    hostfxr_handle context = nullptr;
    hostfxr_initialize_parameters parameters{sizeof(hostfxr_initialize_parameters), nullptr, dotnet.c_str()};
    const int result = initialize(runtimeConfig.c_str(), dotnet.empty() ? nullptr : &parameters, &context);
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
    std::unordered_map<std::string, std::vector<ScriptField>> fields;   // cache per class

    fs::path BuildLog() const { return config.binaries / "build.log"; }

    void StartBuild() {
        // Source files changed from now on trigger another build.
        stamp = SourceStamp(config.project.parent_path(), fileCount);
        const std::string out = config.binaries.string();
        const std::string command = "dotnet build \"" + config.project.string() + "\" -c Release -o \"" + out
                                  + "\" \"-p:ScriptCoreDir=" + out + "\" --nologo -v:q > \"" + BuildLog().string() + "\" 2>&1";
        Emit("[Scripts] Compiling...");
        build = std::async(std::launch::async, [command] { return std::system(command.c_str()); });
    }

    bool Load() {
        const std::string dll = (config.binaries / "Game.dll").u8string();
        if (!managed.load(dll.c_str())) return false;
        loaded = true;
        created.clear();   // every script gets a fresh instance and OnCreate
        fields.clear();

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
    if (!config.dotnet.empty()) s.config.dotnet = fs::absolute(config.dotnet);
    s_engine = this;

    const fs::path core = s.config.binaries / "Oskoma.ScriptCore.dll";
    const fs::path runtimeConfig = s.config.binaries / "Oskoma.ScriptCore.runtimeconfig.json";
    std::error_code error;
    if (!fs::exists(core, error) || !fs::exists(runtimeConfig, error)) {
        std::fprintf(stderr, "[Scripts] Missing files in %s\n", s.config.binaries.string().c_str());
        return false;
    }
    const auto resolve = StartRuntime(runtimeConfig, s.config.dotnet);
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
        || !bind(m.collision, OSKOMA_STR("Collision")) || !bind(m.click, OSKOMA_STR("Click"))
        || !bind(m.trigger, OSKOMA_STR("Trigger")) || !bind(m.setFields, OSKOMA_STR("SetFields"))
        || !bind(m.listFields, OSKOMA_STR("ListFields")) || !bind(m.clear, OSKOMA_STR("Clear")) || !bind(m.list, OSKOMA_STR("ListScripts"))) {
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
            std::ifstream log(s.BuildLog());
            std::unordered_set<std::string> seen;   // dotnet repeats errors in its summary
            for (std::string line; std::getline(log, line);)
                if (line.find("error") != std::string::npos && seen.insert(line).second) Emit(line);
            Emit("[Scripts] Build failed, keeping the previous code");
        } else if (s.Load()) {   // between frames, so no script is running
            Emit("[Scripts] Reloaded");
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
                s.managed.create(object.Id(), object.script.c_str(), FieldsJson(object).c_str());
        });
    s.managed.update(deltaTime);                          // calls OnCreate, OnUpdate, timers
}

void ScriptEngine::Collision(std::uint64_t a, std::uint64_t b, float speed) {
    if (m_impl->loaded) m_impl->managed.collision(a, b, speed);
}

void ScriptEngine::Click(std::uint64_t id) {
    if (m_impl->loaded) m_impl->managed.click(id);
}

void ScriptEngine::Trigger(std::uint64_t a, std::uint64_t b) {
    if (m_impl->loaded) m_impl->managed.trigger(a, b);
}

void ScriptEngine::SetFields(std::uint64_t id, const std::string& json) {
    if (m_impl->loaded) m_impl->managed.setFields(id, json.c_str());
}

const std::vector<ScriptField>& ScriptEngine::Fields(const std::string& className) {
    Impl& s = *m_impl;
    static const std::vector<ScriptField> none;
    if (!s.loaded || className.empty()) return none;
    const auto found = s.fields.find(className);
    if (found != s.fields.end()) return found->second;

    std::vector<ScriptField>& result = s.fields[className];
    std::vector<char> buffer(64 * 1024, '\0');
    s.managed.listFields(className.c_str(), buffer.data(), static_cast<int>(buffer.size()));
    const auto list = nlohmann::json::parse(buffer.data(), nullptr, false);
    if (list.is_array())
        for (const auto& item : list)
            result.push_back({item.at("name").get<std::string>(), item.at("type").get<std::string>(),
                              item.at("value").dump(), item.value("min", 0.0f), item.value("max", 0.0f)});
    return result;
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
    s_engine = nullptr;
}

} // namespace oskoma
