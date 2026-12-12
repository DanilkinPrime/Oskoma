#pragma once
#include <string>
#include "engine.hpp"

struct lua_State;

// Runs the game script and exposes the engine to it.
class Script {
public:
    explicit Script(Engine& engine) : engine(engine) {}
    ~Script() { close(); }

    bool load(const std::string& path);  // fresh Lua state, then start()
    void update(float dt);               // calls update(dt)
    void drawUi();                       // calls draw_ui()
    void close();

    std::string error;                   // empty when everything is fine
    bool wantsQuit = false;

private:
    Engine& engine;
    lua_State* L = nullptr;

    void registerApi();
    bool call(int args);
};
