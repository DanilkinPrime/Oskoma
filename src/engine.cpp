#include "engine.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "raymath.h"

namespace {
// Simple sun + ambient lighting.
const char* VS = R"(#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
uniform mat4 mvp;
uniform mat4 matNormal;
out vec2 uv;
out vec3 normal;
void main() {
    uv = vertexTexCoord;
    normal = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));
    gl_Position = mvp * vec4(vertexPosition, 1.0);
})";

const char* FS = R"(#version 330
in vec2 uv;
in vec3 normal;
uniform sampler2D texture0;
uniform vec4 colDiffuse;
out vec4 finalColor;
void main() {
    vec3 sun = normalize(vec3(0.4, 1.0, 0.6));
    float light = 0.45 + 0.55 * max(dot(normalize(normal), sun), 0.0);
    vec4 base = texture(texture0, uv) * colDiffuse;
    finalColor = vec4(base.rgb * light, base.a);
})";

bool overlap(const BoundingBox& a, const BoundingBox& b) {
    return a.min.x < b.max.x && a.max.x > b.min.x &&
           a.min.y < b.max.y && a.max.y > b.min.y &&
           a.min.z < b.max.z && a.max.z > b.min.z;
}

float& axisOf(Vector3& v, int axis) { return axis == 0 ? v.x : axis == 1 ? v.y : v.z; }
}  // namespace

void Engine::init() {
    shader = LoadShaderFromMemory(VS, FS);
    cube = LoadModelFromMesh(GenMeshCube(1, 1, 1));
    sphere = LoadModelFromMesh(GenMeshSphere(0.5f, 24, 24));
    plane = LoadModelFromMesh(GenMeshPlane(1, 1, 1, 1));
    for (Model* m : {&cube, &sphere, &plane}) m->materials[0].shader = shader;
    white = cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture;
    clear();
}

void Engine::shutdown() {
    // Put the default texture back so textures are not freed twice.
    for (Model* m : {&cube, &sphere, &plane}) {
        m->materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = white;
        UnloadModel(*m);
    }
    for (auto& kv : models) UnloadModel(kv.second);
    for (auto& kv : textures) UnloadTexture(kv.second);
    for (auto& kv : sounds) UnloadSound(kv.second);
    UnloadShader(shader);
}

void Engine::clear() {
    entities.clear();
    gravity = -20.0f;
    sky = {135, 190, 235, 255};
    camera.position = {8, 8, 8};
    camera.target = {0, 0, 0};
    camera.up = {0, 1, 0};
    camera.fovy = 60;
    camera.projection = CAMERA_PERSPECTIVE;
}

int Engine::spawn(const Entity& e) {
    // Load files now so a bad name is reported at the line that used it.
    if (e.shape == Shape::Model) loadModel(e.model);
    if (!e.texture.empty()) loadTexture(e.texture);
    entities[nextId] = e;
    return nextId++;
}

Entity* Engine::get(int id) {
    auto it = entities.find(id);
    return it == entities.end() ? nullptr : &it->second;
}

Model& Engine::loadModel(const std::string& file) {
    auto it = models.find(file);
    if (it != models.end()) return it->second;
    std::string path = "assets/" + file;
    if (!FileExists(path.c_str())) throw std::runtime_error("model not found: " + path);
    // raylib 5.5 crashes on OBJ files without UVs or normals, so check first.
    if (IsFileExtension(path.c_str(), ".obj")) {
        char* text = LoadFileText(path.c_str());
        std::string data = text ? text : "";
        UnloadFileText(text);
        if (data.find("\nvt ") == std::string::npos || data.find("\nvn ") == std::string::npos)
            throw std::runtime_error("OBJ needs UVs and normals (export with both, or use .glb): " + path);
    }
    Model m = LoadModel(path.c_str());
    if (m.meshCount == 0) {
        UnloadModel(m);
        throw std::runtime_error("cannot load model: " + path);
    }
    for (int i = 0; i < m.materialCount; i++) m.materials[i].shader = shader;
    modelBoxes[file] = GetModelBoundingBox(m);
    return models.emplace(file, m).first->second;
}

Texture2D& Engine::loadTexture(const std::string& file) {
    auto it = textures.find(file);
    if (it != textures.end()) return it->second;
    std::string path = "assets/" + file;
    if (!FileExists(path.c_str())) throw std::runtime_error("texture not found: " + path);
    Texture2D t = LoadTexture(path.c_str());
    if (t.id == 0) throw std::runtime_error("cannot load texture: " + path);
    return textures.emplace(file, t).first->second;
}

void Engine::playSound(const std::string& file) {
    auto it = sounds.find(file);
    if (it == sounds.end()) {
        std::string path = "assets/" + file;
        if (!FileExists(path.c_str())) throw std::runtime_error("sound not found: " + path);
        it = sounds.emplace(file, LoadSound(path.c_str())).first;
    }
    PlaySound(it->second);
}

BoundingBox Engine::bounds(const Entity& e) {
    if (e.shape == Shape::Model) {
        loadModel(e.model);
        BoundingBox b = modelBoxes[e.model];
        return {Vector3Add(e.pos, Vector3Multiply(b.min, e.size)),
                Vector3Add(e.pos, Vector3Multiply(b.max, e.size))};
    }
    Vector3 h = Vector3Scale(e.size, 0.5f);
    if (e.shape == Shape::Plane) h.y = 0.01f;
    return {Vector3Subtract(e.pos, h), Vector3Add(e.pos, h)};
}

bool Engine::touching(int a, int b) {
    Entity* x = get(a);
    Entity* y = get(b);
    return x && y && overlap(bounds(*x), bounds(*y));
}

// Box collision: move one axis at a time and push out of solid static boxes.
// Small sub-steps stop fast objects from passing through thin floors.
void Engine::step(float dt) {
    for (auto& [id, e] : entities) {
        if (e.body != Body::Dynamic) continue;
        e.onGround = false;
        e.vel.y += gravity * dt;

        float speed = std::max({std::fabs(e.vel.x), std::fabs(e.vel.y), std::fabs(e.vel.z)});
        int steps = std::clamp(static_cast<int>(speed * dt / 0.2f) + 1, 1, 50);

        for (int s = 0; s < steps; s++) {
            for (int axis = 0; axis < 3; axis++) {
                float move = axisOf(e.vel, axis) * dt / steps;
                if (move == 0) continue;
                axisOf(e.pos, axis) += move;
                if (!e.solid) continue;

                for (auto& [otherId, o] : entities) {
                    if (otherId == id || !o.solid || o.body != Body::Static) continue;
                    BoundingBox a = bounds(e), b = bounds(o);
                    if (!overlap(a, b)) continue;
                    float push = move > 0 ? axisOf(b.min, axis) - axisOf(a.max, axis)
                                          : axisOf(b.max, axis) - axisOf(a.min, axis);
                    axisOf(e.pos, axis) += push;
                    if (axis == 1 && move < 0) e.onGround = true;
                    axisOf(e.vel, axis) = 0;
                }
            }
        }
    }
}

void Engine::render() {
    BeginMode3D(camera);
    for (auto& [id, e] : entities) {
        Model* m = e.shape == Shape::Cube     ? &cube
                   : e.shape == Shape::Sphere ? &sphere
                   : e.shape == Shape::Plane  ? &plane
                                              : &loadModel(e.model);
        Vector3 scale = e.size;
        if (e.shape == Shape::Plane) scale.y = 1;

        Texture2D old = m->materials[0].maps[MATERIAL_MAP_DIFFUSE].texture;
        if (!e.texture.empty()) m->materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = loadTexture(e.texture);
        DrawModelEx(*m, e.pos, {0, 1, 0}, e.yaw, scale, e.color);
        m->materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = old;
    }
    EndMode3D();
}
