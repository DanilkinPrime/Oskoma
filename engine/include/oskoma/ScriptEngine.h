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

// Hosts the .NET runtime and runs the C# scripts of GameObjects. Use one per process.
class ScriptEngine {
public:
    std::function<void()> onLoaded;   // after Game.dll is loaded or reloaded
    std::function<void()> onQuit;     // Engine.Quit()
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
    void Click(std::uint64_t id);    // calls OnClick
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
