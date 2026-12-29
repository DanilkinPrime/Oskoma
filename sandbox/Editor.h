#pragma once
#include <oskoma/Application.h>
#include <oskoma/Assets.h>
#include <oskoma/Audio.h>
#include <oskoma/Framebuffer.h>
#include <oskoma/MeshRenderer.h>
#include <oskoma/PostProcess.h>
#include <oskoma/Scene.h>
#include <oskoma/ScriptEngine.h>
#include <oskoma/SkyRenderer.h>
#include <oskoma/SpriteRenderer.h>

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
    void RenderScene(int width, int height);
    void Pick(glm::vec2 mouse, glm::vec2 size);
    std::filesystem::path ScenePath() const;

    std::filesystem::path m_scripts_dir;
    oskoma::AssetLibrary m_assets;
    oskoma::Scene m_scene;
    oskoma::ScriptEngine m_scripts;
    oskoma::MeshRenderer m_meshes;
    oskoma::SkyRenderer m_skyRenderer;
    oskoma::SpriteRenderer m_sprites;
    oskoma::Framebuffer m_hdr{true};   // the 3D scene, linear
    oskoma::Framebuffer m_viewport;    // after post-processing, with sprites
    oskoma::PostProcess m_post;
    oskoma::Audio m_audio;
    oskoma::Audio::SoundId m_hit = -1, m_shoot = -1;

    std::string m_sceneName = "main";
    std::string m_saved;      // scene as last loaded or saved
    std::string m_snapshot;   // scene before Play
    std::string m_status;
    std::uint64_t m_selected = 0;
    std::uint64_t m_eulerFor = 0;
    glm::vec3 m_euler{0.0f};
    glm::quat m_eulerRotation{1.0f, 0.0f, 0.0f, 0.0f};
    int m_gizmo = 0;          // move, rotate, scale
    bool m_viewportHovered = false;
    bool m_looking = false;
    bool m_imguiReady = false;
    float m_hitCooldown = 0.0f;
    float m_titleTimer = 1.0f;
};
