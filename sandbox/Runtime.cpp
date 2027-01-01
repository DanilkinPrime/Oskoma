#include "Runtime.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

using oskoma::GameObject;
using oskoma::UiType;
namespace fs = std::filesystem;

bool Runtime::Init(const fs::path& scriptsDir, const fs::path& project) {
    if (!m_meshes.Create() || !m_sprites.Create() || !m_sky.Create() || !m_post.Create()) return false;

    // Optional TrueType font for game UI; it also covers Cyrillic.
    std::error_code error;
    const fs::path font = assets.Root() / "fonts" / "ui.ttf";
    ImFontAtlas* fonts = ImGui::GetIO().Fonts;
    if (fonts->Fonts.empty()) fonts->AddFontDefault();   // stays the editor's font
    if (fs::exists(font, error)) m_font = fonts->AddFontFromFileTTF(font.string().c_str(), 18.0f);

    if (audio.Init()) m_hit = audio.Load((assets.Root() / "hit.wav").string());

    scene.onImpact = [this](GameObject& a, GameObject& b, float speed) {
        scripts.Collision(a.Id(), b.Id(), speed);
        if (speed < 1.5f || m_hitCooldown > 0.0f) return;
        audio.Play(m_hit, std::min(speed / 10.0f, 1.0f), 0.85f + 0.3f * std::fmod(speed, 1.0f));
        m_hitCooldown = 0.04f;
    };
    scene.onTrigger = [this](GameObject& a, GameObject& b) { scripts.Trigger(a.Id(), b.Id()); };
    scene.colliderSize = [this](const GameObject& object) {
        const oskoma::Model* model = assets.GetModel(object.model);
        return model ? model->size : glm::vec3(1.0f);
    };

    scripts.onLoaded = [this] { scripts.Call("Sandbox.Game", "HelloWorld"); };
    scripts.onQuit = [this] { quitRequested = true; };
    scripts.onLoadScene = [this](const std::string& name) { m_nextScene = name; };
    scripts.AddScene(scene);

    // An exported game carries its own .NET runtime next to the scripts folder.
    const fs::path dotnet = scriptsDir.parent_path() / "dotnet";
    scripts.Init({scriptsDir, project, fs::is_directory(dotnet, error) ? dotnet : fs::path()});
    return true;
}

void Runtime::Shutdown() {
    scripts.Shutdown();
    scene.Clear();
    audio.Shutdown();
    assets.Clear();
    m_output.Destroy();
    m_hdr.Destroy();
    m_post.Destroy();
    m_meshes.Destroy();
    m_sky.Destroy();
    m_sprites.Destroy();
}

fs::path Runtime::ScenePath(const std::string& name) const {
    return assets.Root() / "scenes" / fs::u8path(name + ".json");
}

void Runtime::ResetRequests() {
    m_clicks.clear();
    m_nextScene.clear();
    m_pressed = 0;
    quitRequested = false;
}

void Runtime::Update(float dt) {
    if (scene.IsRunning())
        for (std::uint64_t id : m_clicks) scripts.Click(id);
    m_clicks.clear();

    m_hitCooldown -= dt;
    scripts.Update(dt, scene.IsRunning());   // C# first, then physics
    scene.Update(dt);

    // Change scenes between frames, when no script is running.
    if (!m_nextScene.empty() && scene.IsRunning()) {
        const std::string name = std::move(m_nextScene);
        std::string error;
        if (name.find_first_of("/\\") != std::string::npos) {
            std::fprintf(stderr, "LoadScene takes a scene name, not a path: %s\n", name.c_str());
        } else if (scene.Load(ScenePath(name), &error)) {   // unchanged if it fails
            scripts.ResetScripts();
            scene.Start();
        } else {
            std::fprintf(stderr, "Cannot load scene '%s': %s\n", name.c_str(), error.c_str());
        }
    }
    m_nextScene.clear();
}

unsigned int Runtime::Render(int width, int height, int pixelsX, int pixelsY, std::uint64_t highlight) {
    const oskoma::Camera3D& camera = scene.camera;
    const glm::mat4 view = camera.View();
    const glm::mat4 projection = camera.Projection(width, height);
    const auto drawable = [](const GameObject& object) { return object.visible && object.ui == UiType::None; };

    m_hdr.Bind(pixelsX, pixelsY);
    // Shadow pass: everything, seen from the light, around what the camera looks at.
    m_meshes.BeginShadows(scene.light, scene.shadows,
                          camera.position + camera.Forward() * scene.shadows.distance * 0.6f);
    scene.ForEach([&](GameObject& object) {
        const oskoma::Model* model = assets.GetModel(object.model);
        if (!model || !drawable(object) || object.glow > 0.0f) return;   // light sources cast none
        const glm::mat4 matrix = object.transform.Matrix();
        for (const auto& mesh : model->meshes) m_meshes.DrawShadow(*mesh, matrix);
    });
    m_meshes.EndShadows();

    m_sky.Draw(view, projection, scene.sky, scene.fog, scene.light, assets.GetTexture(scene.sky.image));
    m_meshes.Begin(projection * view, camera.position, scene.light, scene.fog);
    scene.ForEach([&](GameObject& object) {
        const oskoma::Model* model = assets.GetModel(object.model);
        if (!model || !drawable(object)) return;
        const glm::mat4 matrix = object.transform.Matrix();
        const oskoma::Texture* image = assets.GetTexture(object.texture);
        for (const auto& mesh : model->meshes)
            m_meshes.Draw(*mesh, matrix, object.color, object.Id() == highlight ? 0.25f : 0.0f,
                          image, object.tiling, object.glow);
    });
    m_post.Apply(m_hdr, scene.post, m_output);   // leaves m_output bound

    // Sprites use logical pixels, so the camera takes the unscaled size.
    m_sprites.Begin(scene.camera2D.ViewProjection(width, height));
    scene.ForEach([&](GameObject& object) {
        if (!drawable(object)) return;
        if (const oskoma::Texture* texture = assets.GetTexture(object.sprite))
            m_sprites.Draw(*texture, glm::vec2(object.transform.position), glm::vec2(object.transform.scale),
                           glm::roll(object.transform.rotation), object.color);
    });
    m_output.Unbind();
    return m_output.Texture();
}

GameObject* Runtime::HitUi(glm::vec2 point, glm::vec2 size) {
    GameObject* hit = nullptr;   // later objects are drawn on top
    scene.ForEach([&](GameObject& object) {
        if (object.ui != UiType::None && object.visible && oskoma::Layout(object, size).Contains(point))
            hit = &object;
    });
    return hit;
}

void Runtime::DrawUi(ImDrawList* list, ImVec2 origin, glm::vec2 size, bool interactive) {
    const ImVec2 mouse = ImGui::GetMousePos();
    GameObject* hovered = interactive ? HitUi({mouse.x - origin.x, mouse.y - origin.y}, size) : nullptr;
    const std::uint64_t hover = hovered && hovered->ui == UiType::Button ? hovered->Id() : 0;
    // A click is a press and a release on the same button.
    if (interactive && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) m_pressed = hover;
    if (ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
        if (hover && hover == m_pressed) m_clicks.push_back(hover);
        m_pressed = 0;
    }

    ImFont* font = m_font ? m_font : ImGui::GetFont();
    list->PushClipRect(origin, ImVec2(origin.x + size.x, origin.y + size.y), true);
    scene.ForEach([&](GameObject& object) {
        if (object.ui == UiType::None || !object.visible) return;
        const oskoma::UiRect rect = oskoma::Layout(object, size);
        const ImVec2 a(origin.x + rect.min.x, origin.y + rect.min.y);
        const ImVec2 b(a.x + rect.size.x, a.y + rect.size.y);

        glm::vec4 color = object.color;
        if (object.Id() == hover) {
            const float factor = m_pressed == hover ? 0.8f : 1.2f;
            color = glm::vec4(glm::min(glm::vec3(color) * factor, glm::vec3(1.0f)), color.a);
        }
        const auto packed = [](const glm::vec4& c) {
            return ImGui::ColorConvertFloat4ToU32(ImVec4(c.r, c.g, c.b, c.a));
        };

        const oskoma::Texture* image = assets.GetTexture(object.sprite);
        if (image && (object.ui == UiType::Image || object.ui == UiType::Button || object.ui == UiType::Panel))
            list->AddImage(static_cast<ImTextureID>(image->Id()), a, b, ImVec2(0, 1), ImVec2(1, 0), packed(color));
        else if (object.ui != UiType::Text)
            list->AddRectFilled(a, b, packed(color), 8.0f);

        if ((object.ui == UiType::Text || object.ui == UiType::Button) && !object.text.empty()) {
            const float fontSize = std::clamp(object.fontSize, 6.0f, 200.0f);
            const ImVec2 extent = font->CalcTextSizeA(fontSize, 1e9f, 0.0f, object.text.c_str());
            // Buttons center their label; text lines up with its anchor column.
            const float align = object.ui == UiType::Button ? 0.5f : oskoma::AnchorFraction(object.anchor).x;
            const ImVec2 position(std::floor(a.x + (rect.size.x - extent.x) * align),
                                  std::floor(a.y + (rect.size.y - extent.y) * 0.5f));
            list->AddText(font, fontSize, position, packed(object.textColor), object.text.c_str());
        }
    });
    list->PopClipRect();
}
