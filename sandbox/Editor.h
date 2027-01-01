#pragma once
#include "Runtime.h"

#include <oskoma/Application.h>
#include <oskoma/GameConfig.h>

#include <deque>
#include <filesystem>
#include <string>

class Editor : public oskoma::Application {
public:
    Editor(std::filesystem::path assets, std::filesystem::path scripts);

protected:
    bool Init() override;
    void Update(float deltaTime) override;
    void Render() override;
    void Shutdown() override;
    void OnFilesDropped(const std::vector<std::string>& paths) override;

private:
    void Play();
    void Stop();
    void SaveScene();
    void OpenScene();
    void ThrowCube();
    void DeleteSelected();
    void DuplicateSelected();

    void DrawMenuBar();
    void DrawHierarchy();
    void DrawInspector();
    void DrawEnvironment();
    void DrawPreview(const std::string& image);
    void DrawViewport();
    void DrawConsole();
    void DrawScript(oskoma::GameObject& object);   // class picker and [Export] fields
    void DrawUiOverlay(ImVec2 origin, glm::vec2 size);
    void DrawUiInspector(oskoma::GameObject& object);
    void Pick(glm::vec2 mouse, glm::vec2 size);
    std::filesystem::path ScenePath() const;

    std::filesystem::path m_scripts_dir;
    Runtime m_game;
    oskoma::AssetLibrary& m_assets = m_game.assets;
    oskoma::Scene& m_scene = m_game.scene;
    oskoma::ScriptEngine& m_scripts = m_game.scripts;
    oskoma::GameConfig m_config;
    oskoma::Audio::SoundId m_shoot = -1;

    glm::vec2 m_viewSize{1280.0f, 720.0f};
    bool m_dragging = false, m_resizing = false;
    glm::vec2 m_dragMouse{0.0f}, m_dragStart{0.0f};
    std::string m_sceneName = "main";
    std::string m_saved;      // scene as last loaded or saved
    std::string m_snapshot;   // scene before Play
    std::string m_status;
    std::deque<std::string> m_console;
    bool m_consoleScroll = false;
    std::uint64_t m_selected = 0;
    std::uint64_t m_eulerFor = 0;
    glm::vec3 m_euler{0.0f};
    glm::quat m_eulerRotation{1.0f, 0.0f, 0.0f, 0.0f};
    int m_gizmo = 0;          // move, rotate, scale
    bool m_viewportHovered = false;
    bool m_looking = false;
    bool m_imguiReady = false;
    float m_titleTimer = 1.0f;
};
