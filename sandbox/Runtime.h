#pragma once
#include <oskoma/Assets.h>
#include <oskoma/Audio.h>
#include <oskoma/Framebuffer.h>
#include <oskoma/MeshRenderer.h>
#include <oskoma/PostProcess.h>
#include <oskoma/Scene.h>
#include <oskoma/ScriptEngine.h>
#include <oskoma/SkyRenderer.h>
#include <oskoma/SpriteRenderer.h>
#include <oskoma/Ui.h>

#include <imgui.h>

#include <filesystem>
#include <string>
#include <vector>

// Everything a running game needs. The editor and the player share it, so what
// you see in Play mode is what the exported game does.
class Runtime {
public:
    oskoma::AssetLibrary assets;
    oskoma::Scene scene;
    oskoma::ScriptEngine scripts;
    oskoma::Audio audio;
    bool quitRequested = false;   // set by Engine.Quit() in C#

    // Needs an OpenGL context and an ImGui context. project is empty in the player.
    bool Init(const std::filesystem::path& scriptsDir, const std::filesystem::path& project);
    void Shutdown();

    std::filesystem::path ScenePath(const std::string& name) const;
    void Update(float deltaTime);   // UI clicks, scripts, physics, scene changes
    void ResetRequests();

    // Renders the 3D scene and sprites; returns the texture (bottom row first).
    unsigned int Render(int width, int height, int pixelsX, int pixelsY, std::uint64_t highlight);
    // Draws UI elements; with interactive set, buttons react to the mouse.
    void DrawUi(ImDrawList* list, ImVec2 origin, glm::vec2 size, bool interactive);
    // Topmost visible UI element at a point, or nullptr.
    oskoma::GameObject* HitUi(glm::vec2 point, glm::vec2 size);

private:
    oskoma::MeshRenderer m_meshes;
    oskoma::SkyRenderer m_sky;
    oskoma::SpriteRenderer m_sprites;
    oskoma::Framebuffer m_hdr{true};
    oskoma::Framebuffer m_output;
    oskoma::PostProcess m_post;
    oskoma::Audio::SoundId m_hit = -1;
    ImFont* m_font = nullptr;
    std::vector<std::uint64_t> m_clicks;
    std::uint64_t m_pressed = 0;
    std::string m_nextScene;
    float m_hitCooldown = 0.0f;
};
