#pragma once
#include <map>
#include <string>
#include "raylib.h"

enum class Shape { Cube, Sphere, Plane, Model };
enum class Body { None, Static, Dynamic };

struct Entity {
    Shape shape = Shape::Cube;
    Body body = Body::Static;
    Vector3 pos{0, 0, 0};
    Vector3 size{1, 1, 1};      // for models this is a scale factor
    Vector3 vel{0, 0, 0};
    float yaw = 0;              // degrees around Y (visual only)
    Color color = WHITE;
    std::string tag;
    std::string model;          // file name, for Shape::Model
    std::string texture;        // optional file name
    bool solid = true;          // false = trigger (coins, checkpoints)
    bool onGround = false;
};

class Engine {
public:
    std::map<int, Entity> entities;
    Camera3D camera{};
    float gravity = -20.0f;
    Color sky{135, 190, 235, 255};

    void init();                // call after the window exists
    void shutdown();
    void clear();               // remove all entities, reset settings

    int spawn(const Entity& e);
    Entity* get(int id);
    void destroy(int id) { entities.erase(id); }

    BoundingBox bounds(const Entity& e);
    bool touching(int a, int b);
    void step(float dt);        // physics
    void render();              // draws the 3D scene
    void playSound(const std::string& file);

private:
    int nextId = 1;
    Shader shader{};
    Model cube{}, sphere{}, plane{};
    Texture2D white{};
    std::map<std::string, Model> models;
    std::map<std::string, BoundingBox> modelBoxes;  // cached, slow to compute
    std::map<std::string, Texture2D> textures;
    std::map<std::string, Sound> sounds;

    Model& loadModel(const std::string& file);
    Texture2D& loadTexture(const std::string& file);
};
