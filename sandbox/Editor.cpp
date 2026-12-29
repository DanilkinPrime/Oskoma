#include "Editor.h"

#include <oskoma/Input.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <imgui.h>
#include <imgui_internal.h>   // DockBuilder, for the default layout
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <imgui_stdlib.h>
#include <ImGuizmo.h>

#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <limits>
#include <utility>

using oskoma::GameObject;
using oskoma::Input;
using oskoma::PhysicsType;

namespace {

// A thrown cube; it only exists during Play.
class Projectile : public GameObject {
public:
    void Update(float dt) override {
        m_age += dt;
        if (m_age > 10.0f || transform.position.y < -10.0f) Destroy();
    }
private:
    float m_age = 0.0f;
};

} // namespace

Editor::Editor(std::filesystem::path assets, std::filesystem::path scripts)
    : Application({"Oskoma Editor", 1600, 900, true}), m_scripts_dir(std::move(scripts)) {
    m_assets.SetRoot(std::move(assets));
}

std::filesystem::path Editor::ScenePath() const {
    return m_assets.Root() / "scenes" / std::filesystem::u8path(m_sceneName + ".json");
}

bool Editor::Init() {
    if (!m_meshes.Create() || !m_sprites.Create() || !m_skyRenderer.Create() || !m_post.Create()) return false;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigWindowsMoveFromTitleBarOnly = true;   // dragging in the viewport stays there
    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(NativeWindow(), true);   // chains to the engine's callbacks
    ImGui_ImplOpenGL3_Init("#version 330 core");
    m_imguiReady = true;

    if (m_audio.Init()) {
        m_hit = m_audio.Load((m_assets.Root() / "hit.wav").string());
        m_shoot = m_audio.Load((m_assets.Root() / "shoot.wav").string(), 4);
    }
    m_scene.onImpact = [this](GameObject& a, GameObject& b, float speed) {
        m_scripts.Collision(a.Id(), b.Id(), speed);
        if (speed < 1.5f || m_hitCooldown > 0.0f) return;
        m_audio.Play(m_hit, std::min(speed / 10.0f, 1.0f), 0.85f + 0.3f * std::fmod(speed, 1.0f));
        m_hitCooldown = 0.04f;
    };
    m_scene.colliderSize = [this](const GameObject& object) {
        const oskoma::Model* model = m_assets.GetModel(object.model);
        return model ? model->size : glm::vec3(1.0f);
    };

    OpenScene();

    m_scripts.onLoaded = [this] { m_scripts.Call("Sandbox.Game", "HelloWorld"); };
    m_scripts.AddScene(m_scene);
    m_scripts.Init({m_scripts_dir, OSKOMA_SCRIPT_PROJECT});
    return true;
}

void Editor::Shutdown() {
    m_scripts.Shutdown();
    m_scene.Clear();
    m_audio.Shutdown();
    m_assets.Clear();
    m_viewport.Destroy();
    m_hdr.Destroy();
    m_post.Destroy();
    m_meshes.Destroy();
    m_skyRenderer.Destroy();
    m_sprites.Destroy();
    if (m_imguiReady) {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        m_imguiReady = false;
    }
}

void Editor::OpenScene() {
    Stop();
    std::string error;
    if (m_scene.Load(ScenePath(), &error)) {
        m_status = "Opened " + m_sceneName + ".json";
        m_saved = m_scene.ToJson(false);
        m_selected = 0;
        m_eulerFor = 0;
    } else {
        m_status = "Open failed: " + error;
        std::fprintf(stderr, "%s\n", m_status.c_str());
    }
}

void Editor::SaveScene() {
    if (m_scene.IsRunning()) {
        m_status = "Stop the game before saving";
    } else if (m_scene.Save(ScenePath())) {
        m_saved = m_scene.ToJson(false);
        m_status = "Saved " + m_sceneName + ".json";
    } else {
        m_status = "Could not save " + ScenePath().string();
    }
}

void Editor::Play() {
    if (m_scene.IsRunning()) return;
    m_snapshot = m_scene.ToJson();
    m_scripts.ResetScripts();
    if (m_scene.Start()) m_status = "Playing";
}

void Editor::Stop() {
    if (!m_scene.IsRunning()) return;
    m_scripts.ResetScripts();
    m_scene.FromJson(m_snapshot);   // undoes everything that happened during Play
    m_eulerFor = 0;
    m_status = "Stopped";
}

void Editor::ThrowCube() {
    auto& cube = m_scene.Spawn<Projectile>();
    cube.name = "Projectile";
    cube.model = "cube";
    cube.color = {0.35f, 0.65f, 0.95f, 1.0f};
    cube.transform.position = m_scene.camera.position + m_scene.camera.Forward();
    cube.transform.scale = glm::vec3(0.5f);
    cube.physics = PhysicsType::Dynamic;
    cube.density = 4000.0f;
    cube.glow = 3.0f;
    m_scene.AddBody(cube);
    m_scene.SetVelocity(cube, m_scene.camera.Forward() * 25.0f + glm::vec3(0.0f, 4.0f, 0.0f));
    m_audio.Play(m_shoot, 0.5f);
}

void Editor::DeleteSelected() {
    if (GameObject* object = m_scene.Find(m_selected)) {
        object->Destroy();
        m_scene.RemoveDestroyed();
        m_selected = 0;
    }
}

void Editor::DuplicateSelected() {
    if (GameObject* object = m_scene.Find(m_selected)) {
        GameObject& copy = m_scene.Duplicate(*object);
        copy.name += " copy";
        const float offset = copy.sprite.empty() ? 1.0f : 40.0f;
        copy.transform.position.x += offset;
        m_scene.AddBody(copy);
        m_selected = copy.Id();
    }
}

void Editor::Update(float dt) {
    ImGuiIO& io = ImGui::GetIO();
    const bool typing = io.WantTextInput;

    // Fly camera while the right mouse button is held over the viewport.
    if (Input::WasMousePressed(GLFW_MOUSE_BUTTON_RIGHT) && m_viewportHovered) {
        m_looking = true;
        SetCursorCaptured(true);
        io.ConfigFlags |= ImGuiConfigFlags_NoMouse;
    }
    if (m_looking && !Input::IsMouseDown(GLFW_MOUSE_BUTTON_RIGHT)) {
        m_looking = false;
        SetCursorCaptured(false);
        io.ConfigFlags &= ~ImGuiConfigFlags_NoMouse;
    }
    oskoma::Camera3D& camera = m_scene.camera;
    if (m_looking) {
        const glm::vec2 look = Input::MouseDelta() * 0.12f;
        camera.Rotate(look.x, -look.y);
        glm::vec3 move(0.0f);
        if (Input::IsKeyDown(GLFW_KEY_W)) move += camera.Forward();
        if (Input::IsKeyDown(GLFW_KEY_S)) move -= camera.Forward();
        if (Input::IsKeyDown(GLFW_KEY_D)) move += camera.Right();
        if (Input::IsKeyDown(GLFW_KEY_A)) move -= camera.Right();
        if (Input::IsKeyDown(GLFW_KEY_E)) move.y += 1.0f;
        if (Input::IsKeyDown(GLFW_KEY_Q)) move.y -= 1.0f;
        if (glm::length(move) > 0.0f) camera.position += glm::normalize(move) * 6.0f * dt;
    } else if (!typing) {
        const bool ctrl = Input::IsKeyDown(GLFW_KEY_LEFT_CONTROL) || Input::IsKeyDown(GLFW_KEY_RIGHT_CONTROL);
        if (ctrl && Input::WasKeyPressed(GLFW_KEY_S)) SaveScene();
        if (ctrl && Input::WasKeyPressed(GLFW_KEY_D)) DuplicateSelected();
        if (Input::WasKeyPressed(GLFW_KEY_DELETE)) DeleteSelected();
        if (Input::WasKeyPressed(GLFW_KEY_W)) m_gizmo = 0;
        if (Input::WasKeyPressed(GLFW_KEY_E)) m_gizmo = 1;
        if (Input::WasKeyPressed(GLFW_KEY_R)) m_gizmo = 2;
        if (Input::WasKeyPressed(GLFW_KEY_F) && m_scene.IsRunning()) ThrowCube();
        if (Input::WasKeyPressed(GLFW_KEY_ESCAPE)) Stop();
    }
    if (m_viewportHovered) camera.position += camera.Forward() * Input::ScrollDelta() * 0.8f;

    m_hitCooldown -= dt;
    m_scripts.Update(dt, m_scene.IsRunning());   // C# first, then physics
    m_scene.Update(dt);

    m_titleTimer += dt;
    if (m_titleTimer >= 0.5f) {
        m_titleTimer = 0.0f;
        const bool modified = !m_scene.IsRunning() && m_scene.ToJson(false) != m_saved;
        SetTitle("Oskoma Editor - " + m_sceneName + (modified ? " *" : ""));
    }
}

void Editor::Render() {
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
    ImGuizmo::BeginFrame();

    DrawMenuBar();

    const ImGuiID dock = ImGui::GetID("OskomaDock");
    if (!ImGui::DockBuilderGetNode(dock)) {   // first run: no saved layout yet
        ImGui::DockBuilderAddNode(dock, ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodeSize(dock, ImGui::GetMainViewport()->WorkSize);
        ImGuiID center = dock;
        const ImGuiID left = ImGui::DockBuilderSplitNode(center, ImGuiDir_Left, 0.18f, nullptr, &center);
        const ImGuiID right = ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 0.28f, nullptr, &center);
        ImGui::DockBuilderDockWindow("Hierarchy", left);
        ImGui::DockBuilderDockWindow("Inspector", right);
        ImGui::DockBuilderDockWindow("Viewport", center);
        ImGui::DockBuilderFinish(dock);
    }
    ImGui::DockSpaceOverViewport(dock);

    DrawHierarchy();
    DrawInspector();
    DrawViewport();

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void Editor::DrawMenuBar() {
    if (!ImGui::BeginMainMenuBar()) return;
    const bool running = m_scene.IsRunning();

    if (ImGui::BeginMenu("File")) {
        ImGui::InputText("Scene name", &m_sceneName);
        if (ImGui::MenuItem("Open", nullptr, false, !m_sceneName.empty())) OpenScene();
        if (ImGui::MenuItem("Save", "Ctrl+S", false, !running && !m_sceneName.empty())) SaveScene();
        if (ImGui::MenuItem("New (empty)", nullptr, false, !running)) {
            m_scene.Clear();
            m_scene.light = {};
            m_scene.sky = {};
            m_scene.fog = {};
            m_scene.shadows = {};
            m_scene.post = {};
            m_sceneName = "untitled";
            m_saved.clear();
            m_selected = 0;
        }
        if (ImGui::MenuItem("Reload assets", nullptr, false, !running)) m_assets.Clear();
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Add")) {
        const auto add = [this](const std::string& name) -> GameObject& {
            GameObject& object = m_scene.Spawn();
            object.name = name;
            object.transform.position = m_scene.camera.position + m_scene.camera.Forward() * 6.0f;
            m_selected = object.Id();
            return object;
        };
        if (ImGui::MenuItem("Empty")) add("Empty");
        if (ImGui::MenuItem("Cube")) add("Cube").model = "cube";
        if (ImGui::MenuItem("Sphere")) {
            GameObject& object = add("Sphere");
            object.model = "sphere";
            object.collider = oskoma::ShapeType::Sphere;
        }
        if (ImGui::MenuItem("Capsule")) {
            GameObject& object = add("Capsule");
            object.model = "capsule";
            object.collider = oskoma::ShapeType::Capsule;
        }
        if (ImGui::BeginMenu("Model")) {
            for (const std::string& path : m_assets.List({".glb", ".gltf", ".obj"}))
                if (ImGui::MenuItem(path.c_str()))
                    add(std::filesystem::u8path(path).stem().u8string()).model = path;
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Sprite")) {
            for (const std::string& path : m_assets.List({".png", ".jpg", ".jpeg"}))
                if (ImGui::MenuItem(path.c_str())) {
                    GameObject& object = add(std::filesystem::u8path(path).stem().u8string());
                    object.sprite = path;
                    object.transform.position = {0.0f, 0.0f, 0.0f};
                    object.transform.scale = {96.0f, 96.0f, 1.0f};
                }
            ImGui::EndMenu();
        }
        ImGui::EndMenu();
    }

    ImGui::Separator();
    if (ImGui::Button(running ? "Stop" : "Play")) running ? Stop() : Play();
    ImGui::Separator();
    ImGui::RadioButton("Move (W)", &m_gizmo, 0);
    ImGui::RadioButton("Rotate (E)", &m_gizmo, 1);
    ImGui::RadioButton("Scale (R)", &m_gizmo, 2);
    ImGui::Separator();
    ImGui::TextUnformatted(m_status.c_str());
    ImGui::EndMainMenuBar();
}

void Editor::DrawHierarchy() {
    ImGui::Begin("Hierarchy");
    m_scene.ForEach([this](GameObject& object) {
        ImGui::PushID(static_cast<int>(object.Id()));
        const std::string label = object.name.empty() ? "(unnamed)" : object.name;
        if (ImGui::Selectable(label.c_str(), m_selected == object.Id())) m_selected = object.Id();
        ImGui::PopID();
    });
    ImGui::End();
}

// Shown in the inspector when no object is selected.
void Editor::DrawEnvironment() {
    ImGui::SeparatorText("Light");
    ImGui::DragFloat3("Direction", glm::value_ptr(m_scene.light.direction), 0.02f);
    ImGui::ColorEdit3("Light color", glm::value_ptr(m_scene.light.color));
    ImGui::SliderFloat("Ambient", &m_scene.light.ambient, 0.0f, 1.0f);

    ImGui::SeparatorText("Sky");
    oskoma::Sky& sky = m_scene.sky;
    if (ImGui::BeginCombo("Panorama", sky.image.empty() ? "(gradient)" : sky.image.c_str())) {
        if (ImGui::Selectable("(gradient)", sky.image.empty())) sky.image.clear();
        for (const std::string& path : m_assets.List({".png", ".jpg", ".jpeg"}))
            if (ImGui::Selectable(path.c_str(), sky.image == path)) sky.image = path;
        ImGui::EndCombo();
    }
    if (sky.image.empty()) {
        ImGui::ColorEdit3("Top", glm::value_ptr(sky.top));
        ImGui::ColorEdit3("Horizon", glm::value_ptr(sky.horizon));
        ImGui::ColorEdit3("Ground", glm::value_ptr(sky.ground));
    } else {
        DrawPreview(sky.image);
    }

    ImGui::SeparatorText("Fog");
    oskoma::Fog& fog = m_scene.fog;
    ImGui::Checkbox("Enabled", &fog.enabled);
    ImGui::BeginDisabled(!fog.enabled);
    ImGui::ColorEdit3("Fog color", glm::value_ptr(fog.color));
    ImGui::SliderFloat("Density", &fog.density, 0.0f, 0.2f, "%.3f");
    ImGui::DragFloat("Start distance", &fog.start, 0.2f, 0.0f, 200.0f);
    ImGui::EndDisabled();

    ImGui::SeparatorText("Shadows");
    oskoma::Shadows& shadows = m_scene.shadows;
    ImGui::Checkbox("Cast shadows", &shadows.enabled);
    ImGui::SliderFloat("Strength", &shadows.strength, 0.0f, 1.0f);
    ImGui::SliderFloat("Area size", &shadows.distance, 5.0f, 60.0f);

    ImGui::SeparatorText("Post-processing");
    oskoma::PostProcessSettings& post = m_scene.post;
    ImGui::Checkbox("Bloom", &post.bloom);
    ImGui::SliderFloat("Threshold", &post.threshold, 0.0f, 5.0f);
    ImGui::SliderFloat("Intensity", &post.intensity, 0.0f, 2.0f);
    ImGui::Checkbox("ACES tone mapping", &post.toneMapping);
    ImGui::SliderFloat("Exposure", &post.exposure, 0.1f, 4.0f);

    ImGui::SeparatorText("Camera");
    ImGui::SliderFloat("Field of view", &m_scene.camera.fov, 20.0f, 100.0f);
    ImGui::Spacing();
    ImGui::TextWrapped("Drop images or models onto the window to import them.");
}

void Editor::DrawPreview(const std::string& image) {
    const oskoma::Texture* texture = m_assets.GetTexture(image);
    if (!texture) {
        if (!image.empty()) ImGui::TextDisabled("Cannot load %s", image.c_str());
        return;
    }
    const float longest = static_cast<float>(std::max(texture->Width(), texture->Height()));
    const float width = std::min(ImGui::GetContentRegionAvail().x, 220.0f);
    const ImVec2 size(width * texture->Width() / longest, width * texture->Height() / longest);
    // Textures are stored bottom row first, so flip V.
    ImGui::Image(static_cast<ImTextureID>(texture->Id()), size, ImVec2(0, 1), ImVec2(1, 0));
    ImGui::Text("%d x %d", texture->Width(), texture->Height());
}

// Copies dropped files into the asset folder.
void Editor::OnFilesDropped(const std::vector<std::string>& paths) {
    namespace fs = std::filesystem;
    int imported = 0, skipped = 0;
    for (const std::string& text : paths) {
        const fs::path source = fs::u8path(text);
        std::string extension = source.extension().string();
        std::transform(extension.begin(), extension.end(), extension.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        const char* folder = nullptr;
        if (extension == ".png" || extension == ".jpg" || extension == ".jpeg") folder = "textures";
        else if (extension == ".glb" || extension == ".gltf" || extension == ".obj" || extension == ".mtl") folder = "models";

        std::error_code error;
        if (folder) {
            const fs::path target = m_assets.Root() / folder / source.filename();
            fs::create_directories(target.parent_path(), error);
            // Never overwrite: an existing asset may be in use by a scene.
            if (!error && !fs::exists(target, error) && fs::copy_file(source, target, error)) {
                ++imported;
                continue;
            }
        }
        std::fprintf(stderr, "Not imported (unsupported, already exists or unreadable): %s\n", text.c_str());
        ++skipped;
    }
    m_assets.Clear();   // retry anything that failed to load before
    m_status = "Imported " + std::to_string(imported) + " file(s)";
    if (skipped) m_status += ", skipped " + std::to_string(skipped) + " (see console)";
}

void Editor::DrawInspector() {
    ImGui::Begin("Inspector");
    GameObject* object = m_scene.Find(m_selected);
    if (!object) {
        DrawEnvironment();
        ImGui::End();
        return;
    }

    const bool running = m_scene.IsRunning();
    oskoma::Transform& t = object->transform;
    ImGui::InputText("Name", &object->name);
    ImGui::SeparatorText("Transform");

    glm::vec3 position = t.position;
    if (ImGui::DragFloat3("Position", glm::value_ptr(position), object->sprite.empty() ? 0.05f : 1.0f))
        m_scene.SetPose(*object, position, t.rotation);
    // Keep the typed angles; converting a quaternion back every frame makes them jump.
    if (m_eulerFor != m_selected || std::abs(glm::dot(m_eulerRotation, t.rotation)) < 0.99999f) {
        m_eulerFor = m_selected;
        m_euler = glm::degrees(glm::eulerAngles(t.rotation));
        m_eulerRotation = t.rotation;
    }
    if (ImGui::DragFloat3("Rotation", glm::value_ptr(m_euler), 0.5f)) {
        m_eulerRotation = glm::quat(glm::radians(m_euler));
        m_scene.SetPose(*object, t.position, m_eulerRotation);
    }
    ImGui::BeginDisabled(running);
    ImGui::DragFloat3("Scale", glm::value_ptr(t.scale), object->sprite.empty() ? 0.05f : 1.0f, 0.01f, 10000.0f);

    ImGui::SeparatorText("Appearance");
    const auto combo = [](const char* label, std::string& value, const std::vector<std::string>& options) {
        if (!ImGui::BeginCombo(label, value.empty() ? "(none)" : value.c_str())) return;
        if (ImGui::Selectable("(none)", value.empty())) value.clear();
        for (const std::string& option : options)
            if (ImGui::Selectable(option.c_str(), value == option)) value = option;
        ImGui::EndCombo();
    };
    std::vector<std::string> models = m_assets.List({".glb", ".gltf", ".obj"});
    models.insert(models.begin(), {"cube", "sphere", "capsule"});
    combo("Model", object->model, models);
    combo("Sprite", object->sprite, m_assets.List({".png", ".jpg", ".jpeg"}));
    if (object->sprite.empty()) {
        combo("Texture", object->texture, m_assets.List({".png", ".jpg", ".jpeg"}));
        if (!object->texture.empty()) ImGui::DragFloat("Tiling", &object->tiling, 0.1f, 0.1f, 100.0f);
    }
    ImGui::ColorEdit4("Tint", glm::value_ptr(object->color));
    if (object->sprite.empty()) ImGui::DragFloat("Glow", &object->glow, 0.05f, 0.0f, 20.0f);
    DrawPreview(object->sprite.empty() ? object->texture : object->sprite);

    ImGui::SeparatorText("Behaviour");
    combo("C# script", object->script, m_scripts.ScriptNames());
    int physics = static_cast<int>(object->physics);
    if (ImGui::Combo("Physics", &physics, "None\0Static\0Dynamic\0"))
        object->physics = static_cast<PhysicsType>(physics);
    if (object->physics != PhysicsType::None) {
        int shape = static_cast<int>(object->collider);
        if (ImGui::Combo("Collider", &shape, "Box\0Sphere\0Capsule\0"))
            object->collider = static_cast<oskoma::ShapeType>(shape);
        ImGui::SliderFloat("Bounciness", &object->restitution, 0.0f, 1.0f);
    }
    if (object->physics == PhysicsType::Dynamic) {
        ImGui::DragFloat("Density", &object->density, 10.0f, 1.0f, 20000.0f);
        ImGui::Checkbox("Lock rotation", &object->lockRotation);
    }
    ImGui::Spacing();
    if (ImGui::Button("Duplicate")) DuplicateSelected();
    ImGui::SameLine();
    const bool remove = ImGui::Button("Delete");
    ImGui::EndDisabled();
    if (running) ImGui::TextDisabled("Changes made during Play are discarded on Stop.");
    ImGui::End();
    if (remove) DeleteSelected();
}

void Editor::RenderScene(int width, int height) {
    const glm::mat4 view = m_scene.camera.View();
    const glm::mat4 projection = m_scene.camera.Projection(width, height);

    // Shadow pass: everything, seen from the light, around what the camera looks at.
    const oskoma::Camera3D& camera = m_scene.camera;
    m_meshes.BeginShadows(m_scene.light, m_scene.shadows,
                          camera.position + camera.Forward() * m_scene.shadows.distance * 0.6f);
    m_scene.ForEach([this](GameObject& object) {
        const oskoma::Model* model = m_assets.GetModel(object.model);
        if (!model || object.glow > 0.0f) return;   // light sources cast no shadow
        const glm::mat4 matrix = object.transform.Matrix();
        for (const auto& mesh : model->meshes) m_meshes.DrawShadow(*mesh, matrix);
    });
    m_meshes.EndShadows();

    m_skyRenderer.Draw(view, projection, m_scene.sky, m_scene.fog, m_scene.light,
                       m_assets.GetTexture(m_scene.sky.image));
    m_meshes.Begin(projection * view, m_scene.camera.position, m_scene.light, m_scene.fog);
    m_scene.ForEach([this](GameObject& object) {
        const oskoma::Model* model = m_assets.GetModel(object.model);
        if (!model) return;
        const float highlight = object.Id() == m_selected && !m_scene.IsRunning() ? 0.25f : 0.0f;
        const glm::mat4 matrix = object.transform.Matrix();
        const oskoma::Texture* image = m_assets.GetTexture(object.texture);
        for (const auto& mesh : model->meshes)
            m_meshes.Draw(*mesh, matrix, object.color, highlight, image, object.tiling, object.glow);
    });
}

void Editor::DrawViewport() {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("Viewport");
    ImGui::PopStyleVar();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const ImVec2 size = ImGui::GetContentRegionAvail();
    m_viewportHovered = false;
    if (size.x < 1.0f || size.y < 1.0f) {
        ImGui::End();
        return;
    }
    const int width = static_cast<int>(size.x), height = static_cast<int>(size.y);
    const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;   // HiDPI

    const int pixelsX = static_cast<int>(size.x * scale.x), pixelsY = static_cast<int>(size.y * scale.y);
    m_hdr.Bind(pixelsX, pixelsY);
    RenderScene(width, height);
    m_post.Apply(m_hdr, m_scene.post, m_viewport);   // leaves m_viewport bound
    // Sprites use logical pixels, so the camera takes the unscaled size.
    m_sprites.Begin(m_scene.camera2D.ViewProjection(width, height));
    m_scene.ForEach([this](GameObject& object) {
        if (const oskoma::Texture* texture = m_assets.GetTexture(object.sprite))
            m_sprites.Draw(*texture, glm::vec2(object.transform.position), glm::vec2(object.transform.scale),
                           glm::roll(object.transform.rotation), object.color);
    });
    m_viewport.Unbind();

    ImGui::Image(static_cast<ImTextureID>(m_viewport.Texture()), size, ImVec2(0, 1), ImVec2(1, 0));
    m_viewportHovered = ImGui::IsItemHovered();

    bool gizmo = false;
    GameObject* object = m_scene.Find(m_selected);
    if (object && object->sprite.empty() && !m_scene.IsRunning()) {
        ImGuizmo::SetOrthographic(false);
        ImGuizmo::SetDrawlist();
        ImGuizmo::SetRect(origin.x, origin.y, size.x, size.y);
        const glm::mat4 view = m_scene.camera.View();
        const glm::mat4 projection = m_scene.camera.Projection(width, height);
        glm::mat4 matrix = object->transform.Matrix();
        const ImGuizmo::OPERATION operations[] = {ImGuizmo::TRANSLATE, ImGuizmo::ROTATE, ImGuizmo::SCALE};
        ImGuizmo::Manipulate(glm::value_ptr(view), glm::value_ptr(projection), operations[m_gizmo],
                             m_gizmo == 2 ? ImGuizmo::LOCAL : ImGuizmo::WORLD, glm::value_ptr(matrix));
        if (ImGuizmo::IsUsing()) {
            // Change only the part being edited, so the others don't drift.
            float translation[3], rotation[3], scaling[3];
            ImGuizmo::DecomposeMatrixToComponents(glm::value_ptr(matrix), translation, rotation, scaling);
            if (m_gizmo == 0) object->transform.position = glm::make_vec3(translation);
            if (m_gizmo == 2) object->transform.scale = glm::max(glm::make_vec3(scaling), glm::vec3(0.01f));
            if (m_gizmo == 1) {
                const glm::mat3 basis(glm::normalize(glm::vec3(matrix[0])), glm::normalize(glm::vec3(matrix[1])),
                                      glm::normalize(glm::vec3(matrix[2])));
                object->transform.rotation = glm::normalize(glm::quat_cast(basis));
            }
        }
        gizmo = ImGuizmo::IsOver() || ImGuizmo::IsUsing();
    }

    if (m_viewportHovered && !gizmo && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        const ImVec2 mouse = ImGui::GetMousePos();
        Pick({mouse.x - origin.x, mouse.y - origin.y}, {size.x, size.y});
    }
    ImGui::End();
}

// Selects the object under the mouse: sprites first (drawn on top), then models.
void Editor::Pick(glm::vec2 mouse, glm::vec2 size) {
    const int width = static_cast<int>(size.x), height = static_cast<int>(size.y);
    const glm::vec2 world2D = m_scene.camera2D.ScreenToWorld(mouse, width, height);

    const glm::vec2 ndc(mouse.x / size.x * 2.0f - 1.0f, 1.0f - mouse.y / size.y * 2.0f);
    const glm::mat4 inverse = glm::inverse(m_scene.camera.ViewProjection(width, height));
    glm::vec4 farPoint = inverse * glm::vec4(ndc, 1.0f, 1.0f);
    const glm::vec3 from = m_scene.camera.position;
    const glm::vec3 direction = glm::normalize(glm::vec3(farPoint) / farPoint.w - from);

    std::uint64_t sprite = 0, mesh = 0;
    float nearest = std::numeric_limits<float>::max();
    m_scene.ForEach([&](GameObject& object) {
        const oskoma::Transform& t = object.transform;
        if (!object.sprite.empty()) {
            const glm::vec2 d = glm::abs(world2D - glm::vec2(t.position));
            if (d.x <= std::abs(t.scale.x) * 0.5f && d.y <= std::abs(t.scale.y) * 0.5f) sprite = object.Id();
        }
        const oskoma::Model* model = m_assets.GetModel(object.model);
        if (!model) return;
        // Ray against the model's box, in the object's own space.
        const glm::mat4 toLocal = glm::inverse(t.Matrix());
        const glm::vec3 o = glm::vec3(toLocal * glm::vec4(from, 1.0f));
        const glm::vec3 d = glm::mat3(toLocal) * direction;
        float enter = 0.0f, leave = std::numeric_limits<float>::max();
        for (int axis = 0; axis < 3; ++axis) {
            const float half = model->size[axis] * 0.5f;
            if (std::abs(d[axis]) < 1e-8f) {
                if (std::abs(o[axis]) > half) return;
                continue;
            }
            float a = (-half - o[axis]) / d[axis], b = (half - o[axis]) / d[axis];
            if (a > b) std::swap(a, b);
            enter = std::max(enter, a);
            leave = std::min(leave, b);
        }
        if (enter <= leave && enter < nearest) {
            nearest = enter;
            mesh = object.Id();
        }
    });
    m_selected = sprite ? sprite : mesh;
}
