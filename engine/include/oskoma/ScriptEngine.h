#pragma once
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace oskoma {

class Scene;

struct ScriptConfig {
    std::filesystem::path binaries;   // folder with Oskoma.ScriptCore.dll and Game.dll
    std::filesystem::path project;    // Game.csproj; hot reload is off if it doesn't exist
    std::filesystem::path dotnet;     // private .NET runtime; empty = the installed one
};

// One [Export] field of a script class. Values are JSON text.
struct ScriptField {
    std::string name, type;   // type: float, int, bool, string or vector3
    std::string value;        // as written in the code
    float min = 0.0f, max = 0.0f;   // a slider if max > min
};

// Hosts the .NET runtime and runs the C# scripts of GameObjects. Use one per process.
class ScriptEngine {
public:
    std::function<void()> onLoaded;   // after Game.dll is loaded or reloaded
    std::function<void()> onQuit;     // Engine.Quit()
    std::function<void(const std::string&)> onLog;   // log lines and script errors
    std::function<void(const std::string&)> onLoadScene;   // Engine.LoadScene(name)

    ScriptEngine();
    ~ScriptEngine();
    ScriptEngine(const ScriptEngine&) = delete;
    ScriptEngine& operator=(const ScriptEngine&) = delete;

    void AddScene(Scene& scene);   // call before Init; the scene must outlive scripting
    bool Init(const ScriptConfig& config);
    // Hot reload always; OnCreate for new objects and OnUpdate only if running.
    void Update(float deltaTime, bool running);
    void Collision(std::uint64_t a, std::uint64_t b, float speed);   // calls OnCollision
    void Trigger(std::uint64_t a, std::uint64_t b);   // calls OnTriggerEnter
    void Click(std::uint64_t id);    // calls OnClick
    const std::vector<ScriptField>& Fields(const std::string& className);
    // Changes fields of a running script. json is {"name": value, ...}.
    void SetFields(std::uint64_t id, const std::string& json);
    void ResetScripts();           // drop all script instances
    const std::vector<std::string>& ScriptNames() const;   // Script classes in Game.dll
    void Shutdown();

    // Calls a public static method without parameters in Game.dll.
    bool Call(const char* typeName, const char* methodName);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace oskoma
