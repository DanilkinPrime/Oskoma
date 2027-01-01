#include "Editor.h"

#include <oskoma/Input.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <imgui.h>
#include <nlohmann/json.hpp>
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
    m_game.assets.SetRoot(std::move(assets));
}

std::filesystem::path Editor::ScenePath() const { return m_game.ScenePath(m_sceneName); }

bool Editor::Init() {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigWindowsMoveFromTitleBarOnly = true;   // dragging in the viewport stays there
    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(NativeWindow(), true);   // chains to the engine's callbacks
    ImGui_ImplOpenGL3_Init("#version 330 core");
    m_imguiReady = true;

    m_scripts.onLog = [this](const std::string& line) {
        m_console.push_back(line);
        if (m_console.size() > 500) m_console.pop_front();
        m_consoleScroll = true;
    };
    if (!m_game.Init(m_scripts_dir, OSKOMA_SCRIPT_PROJECT)) return false;
    m_shoot = m_game.audio.Load((m_assets.Root() / "shoot.wav").string(), 4);
    m_config.Load(m_assets.Root() / "game.json");
    OpenScene();
    return true;
}

void Editor::Shutdown() {
    m_game.Shutdown();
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
    m_game.ResetRequests();
    if (m_scene.Start()) m_status = "Playing";
}

void Editor::Stop() {
    if (!m_scene.IsRunning()) return;
    m_scripts.ResetScripts();
    m_game.ResetRequests();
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
    m_game.audio.Play(m_shoot, 0.5f);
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
        if (copy.ui != oskoma::UiType::None) copy.transform.position += glm::vec3(20.0f, 20.0f, 0.0f);
        else copy.transform.position.x += copy.sprite.empty() ? 1.0f : 40.0f;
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
        // Nudge the selected UI element by a pixel.
        GameObject* selected = m_scene.Find(m_selected);
        if (selected && selected->ui != oskoma::UiType::None && !m_scene.IsRunning()) {
            if (Input::WasKeyPressed(GLFW_KEY_LEFT)) selected->transform.position.x -= 1.0f;
            if (Input::WasKeyPressed(GLFW_KEY_RIGHT)) selected->transform.position.x += 1.0f;
            if (Input::WasKeyPressed(GLFW_KEY_UP)) selected->transform.position.y -= 1.0f;
            if (Input::WasKeyPressed(GLFW_KEY_DOWN)) selected->transform.position.y += 1.0f;
        }
    }
    if (m_viewportHovered) camera.position += camera.Forward() * Input::ScrollDelta() * 0.8f;

    m_game.Update(dt);
    if (m_game.quitRequested) {   // Engine.Quit() ends Play, not the editor
        m_game.quitRequested = false;
        Stop();
    }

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

    const ImGuiID dock = ImGui::GetID("OskomaDock2");
    if (!ImGui::DockBuilderGetNode(dock)) {   // first run: no saved layout yet
        ImGui::DockBuilderAddNode(dock, ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodeSize(dock, ImGui::GetMainViewport()->WorkSize);
        ImGuiID center = dock;
        const ImGuiID left = ImGui::DockBuilderSplitNode(center, ImGuiDir_Left, 0.18f, nullptr, &center);
        const ImGuiID right = ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 0.28f, nullptr, &center);
        const ImGuiID bottom = ImGui::DockBuilderSplitNode(center, ImGuiDir_Down, 0.22f, nullptr, &center);
        ImGui::DockBuilderDockWindow("Console", bottom);
        ImGui::DockBuilderDockWindow("Hierarchy", left);
        ImGui::DockBuilderDockWindow("Inspector", right);
        ImGui::DockBuilderDockWindow("Viewport", center);
        ImGui::DockBuilderFinish(dock);
    }
    ImGui::DockSpaceOverViewport(dock);

    DrawHierarchy();
    DrawInspector();
    DrawViewport();
    DrawConsole();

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
        ImGui::Separator();
        if (ImGui::BeginMenu("Game settings")) {
            ImGui::InputText("Title", &m_config.title);
            ImGui::InputText("Start scene", &m_config.startScene);
            ImGui::InputInt("Width", &m_config.width);
            ImGui::InputInt("Height", &m_config.height);
            ImGui::Checkbox("Fullscreen", &m_config.fullscreen);
            ImGui::Checkbox("Esc quits", &m_config.escapeQuits);
            if (ImGui::Button("Save settings"))
                m_status = m_config.Save(m_assets.Root() / "game.json") ? "Saved game.json" : "Could not save game.json";
            ImGui::EndMenu();
        }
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
    if (ImGui::BeginMenu("UI")) {
        const auto add = [this](const char* name, oskoma::UiType type, glm::vec2 size) -> GameObject& {
            GameObject& object = m_scene.Spawn();
            object.name = name;
            object.ui = type;
            object.anchor = 4;   // center
            object.transform.scale = {size.x, size.y, 1.0f};
            m_selected = object.Id();
            return object;
        };
        if (ImGui::MenuItem("Panel"))
            add("Panel", oskoma::UiType::Panel, {320, 200}).color = {0.08f, 0.09f, 0.12f, 0.75f};
        if (ImGui::MenuItem("Text")) add("Text", oskoma::UiType::Text, {240, 40}).text = "Text";
        if (ImGui::MenuItem("Button")) {
            GameObject& button = add("Button", oskoma::UiType::Button, {200, 56});
            button.text = "Button";
            button.color = {0.20f, 0.45f, 0.85f, 1.0f};
        }
        if (ImGui::MenuItem("Image")) add("Image", oskoma::UiType::Image, {128, 128});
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
        const std::string shown = object.ui == oskoma::UiType::None ? label : "[UI] " + label;
        if (ImGui::Selectable(shown.c_str(), m_selected == object.Id())) m_selected = object.Id();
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

    if (object->ui != oskoma::UiType::None) {
        DrawUiInspector(*object);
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
    ImGui::Checkbox("Visible", &object->visible);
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
    ImGui::EndDisabled();
    DrawScript(*object);   // its fields can be tuned during Play
    ImGui::BeginDisabled(running);
    int physics = static_cast<int>(object->physics);
    if (ImGui::Combo("Physics", &physics, "None\0Static\0Dynamic\0Trigger\0"))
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

void Editor::DrawUiInspector(GameObject& object) {
    const bool running = m_scene.IsRunning();
    const char* const types[] = {"", "Panel", "Text", "Button", "Image"};
    ImGui::InputText("Name", &object.name);
    ImGui::SeparatorText(types[static_cast<int>(object.ui)]);
    ImGui::Checkbox("Visible", &object.visible);

    const char* const anchors[] = {"Top left", "Top", "Top right", "Left", "Center", "Right",
                                   "Bottom left", "Bottom", "Bottom right"};
    int anchor = object.anchor;
    if (ImGui::Combo("Anchor", &anchor, anchors, 9)) {
        // Change the anchor without moving the element on screen.
        const glm::vec2 before = oskoma::Layout(object, m_viewSize).min;
        object.anchor = anchor;
        const glm::vec2 offset = before - oskoma::Layout(object, m_viewSize).min;
        object.transform.position += glm::vec3(offset, 0.0f);
    }
    ImGui::DragFloat2("Offset", &object.transform.position.x, 1.0f);
    ImGui::DragFloat2("Size", &object.transform.scale.x, 1.0f, 4.0f, 4000.0f);

    if (object.ui == oskoma::UiType::Text || object.ui == oskoma::UiType::Button) {
        ImGui::InputTextMultiline("Text", &object.text, ImVec2(0.0f, ImGui::GetTextLineHeight() * 3.5f));
        ImGui::DragFloat("Font size", &object.fontSize, 0.5f, 6.0f, 200.0f);
        ImGui::ColorEdit4("Text color", glm::value_ptr(object.textColor));
    }
    if (object.ui != oskoma::UiType::Text) {
        const std::vector<std::string> images = m_assets.List({".png", ".jpg", ".jpeg"});
        if (ImGui::BeginCombo("Image", object.sprite.empty() ? "(none)" : object.sprite.c_str())) {
            if (ImGui::Selectable("(none)", object.sprite.empty())) object.sprite.clear();
            for (const std::string& path : images)
                if (ImGui::Selectable(path.c_str(), object.sprite == path)) object.sprite = path;
            ImGui::EndCombo();
        }
        ImGui::ColorEdit4("Color", glm::value_ptr(object.color));
    }

    ImGui::BeginDisabled(running);
    ImGui::SeparatorText("Behaviour");
    ImGui::EndDisabled();
    DrawScript(object);
    ImGui::BeginDisabled(running);
    ImGui::Spacing();
    if (ImGui::Button("Bring forward")) m_scene.Move(object, 1);
    ImGui::SameLine();
    if (ImGui::Button("Send back")) m_scene.Move(object, -1);
    if (ImGui::Button("Duplicate")) DuplicateSelected();
    ImGui::SameLine();
    const bool remove = ImGui::Button("Delete");
    ImGui::EndDisabled();
    if (remove) DeleteSelected();   // `object` is gone after this
}

void Editor::DrawScript(GameObject& object) {
    const bool running = m_scene.IsRunning();
    ImGui::BeginDisabled(running);
    if (ImGui::BeginCombo("C# script", object.script.empty() ? "(none)" : object.script.c_str())) {
        const auto choose = [&object](const std::string& name) {
            if (name != object.script) object.fields.clear();
            object.script = name;
        };
        if (ImGui::Selectable("(none)", object.script.empty())) choose("");
        for (const std::string& name : m_scripts.ScriptNames())
            if (ImGui::Selectable(name.c_str(), object.script == name)) choose(name);
        ImGui::EndCombo();
    }
    ImGui::EndDisabled();

    using Json = nlohmann::json;
    for (const oskoma::ScriptField& field : m_scripts.Fields(object.script)) {
        const auto saved = object.fields.find(field.name);
        const bool overridden = saved != object.fields.end();
        Json value = Json::parse(overridden ? saved->second : field.value, nullptr, false);
        const Json original = Json::parse(field.value, nullptr, false);
        if (value.type_name() != original.type_name()) value = original;   // the code changed

        ImGui::PushID(field.name.c_str());
        const char* label = field.name.c_str();
        const bool slider = field.max > field.min;
        bool changed = false;
        if (field.type == "float") {
            float number = value.get<float>();
            changed = slider ? ImGui::SliderFloat(label, &number, field.min, field.max)
                             : ImGui::DragFloat(label, &number, 0.1f);
            if (changed) value = number;
        } else if (field.type == "int") {
            int number = value.get<int>();
            changed = slider ? ImGui::SliderInt(label, &number, static_cast<int>(field.min), static_cast<int>(field.max))
                             : ImGui::DragInt(label, &number);
            if (changed) value = number;
        } else if (field.type == "bool") {
            bool flag = value.get<bool>();
            changed = ImGui::Checkbox(label, &flag);
            if (changed) value = flag;
        } else if (field.type == "string") {
            std::string text = value.get<std::string>();
            changed = ImGui::InputText(label, &text);
            if (changed) value = text;
        } else if (field.type == "vector3") {
            glm::vec3 v(value.at(0).get<float>(), value.at(1).get<float>(), value.at(2).get<float>());
            changed = ImGui::DragFloat3(label, &v.x, 0.1f);
            if (changed) value = {v.x, v.y, v.z};
        }
        bool reset = false;
        if (overridden) {
            ImGui::SameLine();
            reset = ImGui::SmallButton("Reset");
        }
        ImGui::PopID();

        if (changed) object.fields[field.name] = value.dump(-1, ' ', false, Json::error_handler_t::replace);
        if (reset) {
            object.fields.erase(field.name);
            value = original;
        }
        if ((changed || reset) && running) m_scripts.SetFields(object.Id(), Json{{field.name, value}}.dump());
    }
    if (running && !object.script.empty()) ImGui::TextDisabled("Changes made during Play are undone by Stop.");
}

void Editor::DrawConsole() {
    if (ImGui::Begin("Console")) {
        if (ImGui::Button("Clear")) m_console.clear();
        ImGui::SameLine();
        const bool copy = ImGui::Button("Copy");
        ImGui::BeginChild("lines");
        std::string all;
        for (const std::string& line : m_console) {
            const bool bad = line.find("failed") != std::string::npos || line.find("error") != std::string::npos
                          || line.find("Cannot") != std::string::npos;
            if (bad) ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 120, 110, 255));
            ImGui::TextWrapped("%s", line.c_str());
            if (bad) ImGui::PopStyleColor();
            if (copy) all += line + "\n";
        }
        if (copy) ImGui::SetClipboardText(all.c_str());
        if (m_consoleScroll) ImGui::SetScrollHereY(1.0f);
        m_consoleScroll = false;
        ImGui::EndChild();
    }
    ImGui::End();
}

// Outline, move and resize of UI elements while editing.
void Editor::DrawUiOverlay(ImVec2 origin, glm::vec2 size) {
    GameObject* object = m_scene.Find(m_selected);
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left) || !object) m_dragging = false;
    if (!object || object->ui == oskoma::UiType::None) return;

    const ImVec2 mouse = ImGui::GetMousePos();
    if (m_dragging) {
        glm::vec2 value = m_dragStart + glm::vec2(mouse.x, mouse.y) - m_dragMouse;
        const float grid = ImGui::GetIO().KeyCtrl ? 8.0f : 1.0f;
        value = glm::round(value / grid) * grid;
        if (m_resizing) {
            // Keep the top-left corner where it is, whatever the anchor.
            const glm::vec2 before = oskoma::Layout(*object, size).min;
            object->transform.scale = glm::vec3(glm::max(value, glm::vec2(8.0f)), 1.0f);
            const glm::vec2 shift = before - oskoma::Layout(*object, size).min;
            object->transform.position += glm::vec3(shift, 0.0f);
        } else {
            object->transform.position = glm::vec3(value, 0.0f);
        }
    }

    const oskoma::UiRect rect = oskoma::Layout(*object, size);
    const ImVec2 a(origin.x + rect.min.x, origin.y + rect.min.y), b(a.x + rect.size.x, a.y + rect.size.y);
    ImDrawList* list = ImGui::GetWindowDrawList();
    list->AddRect(a, b, IM_COL32(255, 190, 60, 255));
    list->AddRectFilled(ImVec2(b.x - 5, b.y - 5), ImVec2(b.x + 5, b.y + 5), IM_COL32(255, 190, 60, 255));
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
    const glm::vec2 view2(size.x, size.y);
    m_viewSize = view2;
    const bool running = m_scene.IsRunning();
    const unsigned int texture = m_game.Render(width, height, static_cast<int>(size.x * scale.x),
                                               static_cast<int>(size.y * scale.y), running ? 0 : m_selected);
    ImGui::Image(static_cast<ImTextureID>(texture), size, ImVec2(0, 1), ImVec2(1, 0));
    m_viewportHovered = ImGui::IsItemHovered();
    m_game.DrawUi(ImGui::GetWindowDrawList(), origin, view2, running && m_viewportHovered);

    bool gizmo = false;
    GameObject* object = m_scene.Find(m_selected);
    if (object && object->sprite.empty() && object->ui == oskoma::UiType::None && !running) {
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
        const glm::vec2 local(mouse.x - origin.x, mouse.y - origin.y);
        GameObject* current = m_scene.Find(m_selected);
        // The corner handle of the selected element wins over what is under it.
        bool handle = false;
        if (!running && current && current->ui != oskoma::UiType::None) {
            const oskoma::UiRect rect = oskoma::Layout(*current, view2);
            handle = glm::length(local - (rect.min + rect.size)) < 9.0f;
        }
        GameObject* ui = handle ? current : m_game.HitUi(local, view2);
        if (ui && !running) {
            m_selected = ui->Id();
            m_dragging = true;
            m_resizing = handle;
            m_dragMouse = {mouse.x, mouse.y};
            m_dragStart = glm::vec2(handle ? ui->transform.scale : ui->transform.position);
        } else if (!ui) {
            Pick(local, view2);
        }
    }
    if (!running) DrawUiOverlay(origin, view2);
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
        if (object.ui != oskoma::UiType::None || !object.visible) return;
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
