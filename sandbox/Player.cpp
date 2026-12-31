// The exported game: no editor, just the start scene running.
#include "Runtime.h"

#include <oskoma/Application.h>
#include <oskoma/GameConfig.h>
#include <oskoma/Input.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <cstdio>
#include <filesystem>

namespace fs = std::filesystem;

class Player : public oskoma::Application {
public:
    Player(fs::path folder, oskoma::GameConfig config)
        : Application({config.title, config.width, config.height, true, config.fullscreen}),
          m_folder(std::move(folder)), m_config(std::move(config)) {
        m_game.assets.SetRoot(m_folder / "assets");
    }

protected:
    bool Init() override {
        ImGui::CreateContext();
        ImGui::GetIO().IniFilename = nullptr;   // a game writes no layout file
        ImGui_ImplGlfw_InitForOpenGL(NativeWindow(), true);
        ImGui_ImplOpenGL3_Init("#version 330 core");
        m_imguiReady = true;

        if (!m_game.Init(m_folder / "scripts", {})) return false;
        std::string error;
        if (!m_game.scene.Load(m_game.ScenePath(m_config.startScene), &error)) {
            std::fprintf(stderr, "Cannot load start scene '%s': %s\n", m_config.startScene.c_str(), error.c_str());
            return false;
        }
        return m_game.scene.Start();
    }

    void Update(float dt) override {
        if (m_config.escapeQuits && oskoma::Input::WasKeyPressed(GLFW_KEY_ESCAPE)) Quit();
        m_game.Update(dt);
        if (m_game.quitRequested) Quit();
    }

    void Render() override {
        int pixelsX = 0, pixelsY = 0;
        glfwGetFramebufferSize(NativeWindow(), &pixelsX, &pixelsY);
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        const glm::vec2 size(static_cast<float>(Width()), static_cast<float>(Height()));
        const unsigned int image = m_game.Render(Width(), Height(), pixelsX, pixelsY, 0);
        ImDrawList* list = ImGui::GetBackgroundDrawList();
        list->AddImage(static_cast<ImTextureID>(image), ImVec2(0, 0), ImVec2(size.x, size.y),
                       ImVec2(0, 1), ImVec2(1, 0));
        m_game.DrawUi(list, ImVec2(0, 0), size, true);

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    }

    void Shutdown() override {
        m_game.Shutdown();
        if (m_imguiReady) {
            ImGui_ImplOpenGL3_Shutdown();
            ImGui_ImplGlfw_Shutdown();
            ImGui::DestroyContext();
        }
    }

private:
    fs::path m_folder;
    oskoma::GameConfig m_config;
    Runtime m_game;
    bool m_imguiReady = false;
};

int main(int, char** argv) {
    const fs::path folder = fs::absolute(fs::path(argv[0])).parent_path();
#ifdef _WIN32
    // The game has no console window, so messages go to a file.
    const std::string log = (folder / "log.txt").string();
    if (std::freopen(log.c_str(), "w", stdout)) std::freopen(log.c_str(), "a", stderr);
#endif
    oskoma::GameConfig config;
    config.Load(folder / "assets" / "game.json");
    Player player(folder, config);
    return player.Run();
}
