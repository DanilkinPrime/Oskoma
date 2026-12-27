#include <oskoma/Application.h>
#include <oskoma/Camera.h>
#include <oskoma/Input.h>
#include <oskoma/Mesh.h>
#include <oskoma/SpriteRenderer.h>
#include <oskoma/Texture.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

using oskoma::Input;

class Game : public oskoma::Application {
public:
    explicit Game(std::filesystem::path assets) : m_assets(std::move(assets)) {}

protected:
    bool Init() override {
        return m_sprites.Create()
            && m_cube.CreateCube()
            && m_player.Load((m_assets / "player.png").string());
    }

    void Update(float dt) override {
        if (Input::WasKeyPressed(GLFW_KEY_ESCAPE)) Quit();

        // 3D camera: WASD + Q/E to fly, hold right mouse button to look.
        if (Input::WasMousePressed(GLFW_MOUSE_BUTTON_RIGHT))  SetCursorCaptured(true);
        if (Input::WasMouseReleased(GLFW_MOUSE_BUTTON_RIGHT)) SetCursorCaptured(false);
        if (Input::IsMouseDown(GLFW_MOUSE_BUTTON_RIGHT)) {
            const glm::vec2 look = Input::MouseDelta() * 0.12f;   // no dt: already per-frame
            m_camera3D.Rotate(look.x, -look.y);
        }
        glm::vec3 move(0.0f);
        if (Input::IsKeyDown(GLFW_KEY_W)) move += m_camera3D.Forward();
        if (Input::IsKeyDown(GLFW_KEY_S)) move -= m_camera3D.Forward();
        if (Input::IsKeyDown(GLFW_KEY_D)) move += m_camera3D.Right();
        if (Input::IsKeyDown(GLFW_KEY_A)) move -= m_camera3D.Right();
        if (Input::IsKeyDown(GLFW_KEY_E)) move.y += 1.0f;
        if (Input::IsKeyDown(GLFW_KEY_Q)) move.y -= 1.0f;
        if (glm::length(move) > 0.0f) m_camera3D.position += glm::normalize(move) * 4.0f * dt;

        // Sprite: arrow keys.
        glm::vec2 direction(0.0f);
        if (Input::IsKeyDown(GLFW_KEY_RIGHT)) direction.x += 1.0f;
        if (Input::IsKeyDown(GLFW_KEY_LEFT))  direction.x -= 1.0f;
        if (Input::IsKeyDown(GLFW_KEY_UP))    direction.y += 1.0f;
        if (Input::IsKeyDown(GLFW_KEY_DOWN))  direction.y -= 1.0f;
        if (glm::length(direction) > 0.0f) m_playerPosition += glm::normalize(direction) * 300.0f * dt;

        // Left click stamps a sprite, wheel zooms the 2D camera, Space resets.
        if (Input::WasMousePressed(GLFW_MOUSE_BUTTON_LEFT))
            m_stamps.push_back(m_camera2D.ScreenToWorld(Input::MousePosition(), Width(), Height()));
        m_camera2D.zoom = std::clamp(m_camera2D.zoom * std::pow(1.1f, Input::ScrollDelta()), 0.25f, 4.0f);
        if (Input::WasKeyPressed(GLFW_KEY_SPACE)) {
            m_camera2D = {};
            m_camera3D = {};
            m_playerPosition = kStart;
            m_stamps.clear();
        }

        m_time += dt;

        // Frame time in the title, twice a second.
        m_statTime += dt;
        ++m_statFrames;
        if (m_statTime >= 0.5f) {
            const float ms = 1000.0f * m_statTime / m_statFrames;
            SetTitle("Oskoma | " + std::to_string(ms).substr(0, 5) + " ms | "
                     + std::to_string(static_cast<int>(1000.0f / ms + 0.5f)) + " FPS");
            m_statTime = 0.0f;
            m_statFrames = 0;
        }
    }

    void Render() override {
        // 3D scene first.
        const glm::mat4 viewProjection = m_camera3D.ViewProjection(Width(), Height());
        for (int i = -1; i <= 1; ++i) {
            glm::mat4 model = glm::translate(glm::mat4(1.0f), glm::vec3(i * 2.2f, 0.0f, 0.0f));
            model = glm::rotate(model, m_time * 0.8f + i, glm::normalize(glm::vec3(0.3f, 1.0f, 0.2f)));
            m_cube.Draw(viewProjection, model);
        }

        // 2D sprites on top.
        m_sprites.Begin(m_camera2D.ViewProjection(Width(), Height()));
        for (const glm::vec2& position : m_stamps)
            m_sprites.Draw(m_player, position, {48.0f, 48.0f}, 0.0f, {1.0f, 1.0f, 1.0f, 0.7f});
        m_sprites.Draw(m_player, m_playerPosition, {96.0f, 96.0f});
    }

    void Shutdown() override {
        m_player.Destroy();
        m_cube.Destroy();
        m_sprites.Destroy();
    }

private:
    std::filesystem::path m_assets;
    const glm::vec2 kStart{0.0f, -200.0f};

    oskoma::SpriteRenderer m_sprites;
    oskoma::Mesh m_cube;
    oskoma::Texture m_player;
    oskoma::Camera2D m_camera2D;
    oskoma::Camera3D m_camera3D;
    glm::vec2 m_playerPosition = kStart;
    std::vector<glm::vec2> m_stamps;
    float m_time = 0.0f;
    float m_statTime = 0.0f;
    int m_statFrames = 0;
};

int main(int, char** argv) {
    // Assets sit next to the executable, so the build folder can be moved anywhere.
    Game game(std::filesystem::path(argv[0]).parent_path() / "assets");
    return game.Run();
}
