#include "oskoma/Scene.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

using Json = nlohmann::ordered_json;   // keeps keys readable and diffs stable

namespace oskoma {
namespace {

// Six decimals: enough precision, without 0.4 turning into 0.4000000059604645.
double Number(float value) { return std::round(static_cast<double>(value) * 1e6) / 1e6; }

template <class V>
Json Array(const V& v, int count) {
    Json array = Json::array();
    for (int i = 0; i < count; ++i) array.push_back(Number(v[i]));
    return array;
}

template <class V>
void Read(const Json& json, const char* key, V& v, int count) {
    if (!json.contains(key)) return;
    for (int i = 0; i < count; ++i) v[i] = json.at(key).at(i).get<float>();
}

const char* const kPhysics[] = {"none", "static", "dynamic", "trigger"};
const char* const kShapes[] = {"box", "sphere", "capsule"};
const char* const kUi[] = {"none", "panel", "text", "button", "image"};

} // namespace

std::string Scene::ToJson(bool includeView) const {
    Json root;
    root["version"] = 1;
    root["light"] = {{"direction", Array(light.direction, 3)}, {"color", Array(light.color, 3)},
                     {"ambient", Number(light.ambient)}};
    root["sky"] = {{"image", sky.image}, {"top", Array(sky.top, 3)}, {"horizon", Array(sky.horizon, 3)},
                   {"ground", Array(sky.ground, 3)}};
    root["fog"] = {{"enabled", fog.enabled}, {"color", Array(fog.color, 3)},
                   {"density", Number(fog.density)}, {"start", Number(fog.start)}};
    root["shadows"] = {{"enabled", shadows.enabled}, {"strength", Number(shadows.strength)},
                       {"distance", Number(shadows.distance)}};
    root["post"] = {{"bloom", post.bloom}, {"threshold", Number(post.threshold)},
                    {"intensity", Number(post.intensity)}, {"toneMapping", post.toneMapping},
                    {"exposure", Number(post.exposure)}};
    if (includeView)
        root["camera"] = {{"position", Array(camera.position, 3)}, {"yaw", Number(camera.yaw)},
                          {"pitch", Number(camera.pitch)}, {"fov", Number(camera.fov)}};
    Json& objects = root["objects"] = Json::array();
    for (const auto& object : m_objects) {
        if (object->IsDestroyed()) continue;
        const Transform& t = object->transform;
        const float rotation[4] = {t.rotation.w, t.rotation.x, t.rotation.y, t.rotation.z};
        Json json;
        json["id"] = object->m_id;
        json["name"] = object->name;
        json["position"] = Array(t.position, 3);
        json["rotation"] = Array(rotation, 4);
        json["scale"] = Array(t.scale, 3);
        if (!object->model.empty()) json["model"] = object->model;
        if (!object->sprite.empty()) json["sprite"] = object->sprite;
        if (!object->script.empty()) json["script"] = object->script;
        if (!object->fields.empty()) {
            Json& fields = json["fields"] = Json::object();
            for (const auto& [name, value] : object->fields) {
                Json parsed = Json::parse(value, nullptr, false);
                if (!parsed.is_discarded()) fields[name] = std::move(parsed);
            }
        }
        if (!object->texture.empty()) {
            json["texture"] = object->texture;
            json["tiling"] = Number(object->tiling);
        }
        json["color"] = Array(object->color, 4);
        json["physics"] = kPhysics[static_cast<int>(object->physics)];
        json["density"] = Number(object->density);
        json["collider"] = kShapes[static_cast<int>(object->collider)];
        json["restitution"] = Number(object->restitution);
        if (object->lockRotation) json["lockRotation"] = true;
        if (object->glow > 0.0f) json["glow"] = Number(object->glow);
        if (!object->visible) json["visible"] = false;
        if (object->ui != UiType::None)
            json["ui"] = {{"type", kUi[static_cast<int>(object->ui)]}, {"anchor", object->anchor},
                          {"text", object->text}, {"fontSize", Number(object->fontSize)},
                          {"textColor", Array(object->textColor, 4)}};
        objects.push_back(std::move(json));
    }
    return root.dump(2, ' ', false, Json::error_handler_t::replace) + "\n";
}

bool Scene::FromJson(const std::string& text, std::string* error) {
    // Parse into temporaries first, so a bad file changes nothing.
    std::vector<std::unique_ptr<GameObject>> objects;
    std::unordered_map<std::uint64_t, GameObject*> ids;
    Light newLight;
    Sky newSky;   // defaults if an older scene file has none
    Fog newFog;
    Shadows newShadows;
    PostProcessSettings newPost;
    Camera3D newCamera = camera;
    std::uint64_t nextId = 1;
    try {
        const Json root = Json::parse(text);
        if (root.at("version").get<int>() != 1) throw std::runtime_error("unsupported version");
        if (root.contains("light")) {
            const Json& l = root.at("light");
            Read(l, "direction", newLight.direction, 3);
            Read(l, "color", newLight.color, 3);
            newLight.ambient = l.value("ambient", newLight.ambient);
        }
        if (root.contains("sky")) {
            const Json& s = root.at("sky");
            newSky.image = s.value("image", std::string());
            Read(s, "top", newSky.top, 3);
            Read(s, "horizon", newSky.horizon, 3);
            Read(s, "ground", newSky.ground, 3);
        }
        if (root.contains("fog")) {
            const Json& f = root.at("fog");
            newFog.enabled = f.value("enabled", false);
            Read(f, "color", newFog.color, 3);
            newFog.density = f.value("density", newFog.density);
            newFog.start = f.value("start", newFog.start);
        }
        if (root.contains("shadows")) {
            const Json& s = root.at("shadows");
            newShadows.enabled = s.value("enabled", newShadows.enabled);
            newShadows.strength = s.value("strength", newShadows.strength);
            newShadows.distance = s.value("distance", newShadows.distance);
        }
        if (root.contains("post")) {
            const Json& p = root.at("post");
            newPost.bloom = p.value("bloom", newPost.bloom);
            newPost.threshold = p.value("threshold", newPost.threshold);
            newPost.intensity = p.value("intensity", newPost.intensity);
            newPost.toneMapping = p.value("toneMapping", newPost.toneMapping);
            newPost.exposure = p.value("exposure", newPost.exposure);
        }
        if (root.contains("camera")) {
            const Json& c = root.at("camera");
            Read(c, "position", newCamera.position, 3);
            newCamera.yaw = c.value("yaw", newCamera.yaw);
            newCamera.pitch = c.value("pitch", newCamera.pitch);
            newCamera.fov = c.value("fov", newCamera.fov);
        }
        for (const Json& json : root.at("objects")) {
            auto object = std::make_unique<GameObject>();
            std::uint64_t id = json.value("id", std::uint64_t{0});
            if (id == 0 || ids.count(id)) id = nextId;
            object->m_id = id;
            nextId = std::max(nextId, id + 1);
            object->name = json.value("name", std::string("Object"));
            object->model = json.value("model", std::string());
            object->sprite = json.value("sprite", std::string());
            object->script = json.value("script", std::string());
            object->texture = json.value("texture", std::string());
            if (json.contains("fields"))
                for (const auto& [name, value] : json.at("fields").items()) object->fields[name] = value.dump();
            object->tiling = json.value("tiling", 1.0f);
            const std::string shape = json.value("collider", std::string("box"));
            object->collider = shape == "sphere" ? ShapeType::Sphere
                             : shape == "capsule" ? ShapeType::Capsule : ShapeType::Box;
            object->restitution = json.value("restitution", 0.1f);
            object->lockRotation = json.value("lockRotation", false);
            object->glow = json.value("glow", 0.0f);
            object->visible = json.value("visible", true);
            if (json.contains("ui")) {
                const Json& u = json.at("ui");
                const std::string type = u.value("type", std::string("panel"));
                for (int i = 1; i < 5; ++i)
                    if (type == kUi[i]) object->ui = static_cast<UiType>(i);
                object->anchor = std::clamp(u.value("anchor", 0), 0, 8);
                object->text = u.value("text", std::string());
                object->fontSize = u.value("fontSize", 24.0f);
                Read(u, "textColor", object->textColor, 4);
            }
            object->density = json.value("density", 1000.0f);
            const std::string physics = json.value("physics", std::string("none"));
            object->physics = physics == "static" ? PhysicsType::Static
                            : physics == "dynamic" ? PhysicsType::Dynamic
                            : physics == "trigger" ? PhysicsType::Trigger : PhysicsType::None;
            Transform& t = object->transform;
            float rotation[4] = {1, 0, 0, 0};
            Read(json, "position", t.position, 3);
            Read(json, "rotation", rotation, 4);
            Read(json, "scale", t.scale, 3);
            Read(json, "color", object->color, 4);
            t.rotation = glm::normalize(glm::quat(rotation[0], rotation[1], rotation[2], rotation[3]));
            ids[id] = object.get();
            objects.push_back(std::move(object));
        }
    } catch (const std::exception& e) {
        if (error) *error = e.what();
        return false;
    }
    Clear();
    m_objects = std::move(objects);
    m_ids = std::move(ids);
    m_nextId = nextId;
    light = newLight;
    sky = newSky;
    fog = newFog;
    shadows = newShadows;
    post = newPost;
    camera = newCamera;
    return true;
}

bool Scene::Save(const std::filesystem::path& path) const {
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);
    // Write beside the target and rename, so a crash can't leave half a scene.
    std::filesystem::path temporary = path;
    temporary += ".tmp";
    {
        std::ofstream file(temporary, std::ios::binary);
        file << ToJson();
        file.close();
        if (!file) return false;
    }
    std::filesystem::rename(temporary, path, error);
    return !error;
}

bool Scene::Load(const std::filesystem::path& path, std::string* error) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        if (error) *error = "cannot open " + path.string();
        return false;
    }
    std::ostringstream text;
    text << file.rdbuf();
    return FromJson(text.str(), error);
}

} // namespace oskoma
