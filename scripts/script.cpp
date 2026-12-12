#include "script.hpp"

#include <cstring>
#include <stdexcept>

// Lua is compiled as C++ (see CMakeLists.txt), so no extern "C" here.
#include "lauxlib.h"
#include "lua.h"
#include "lualib.h"

namespace {
const char* ENTITY = "Entity";

Engine& engineOf(lua_State* L) {
    return *static_cast<Engine*>(lua_touserdata(L, lua_upvalueindex(1)));
}
Script& scriptOf(lua_State* L) {
    return *static_cast<Script*>(lua_touserdata(L, lua_upvalueindex(2)));
}

int entityId(lua_State* L, int i) { return *static_cast<int*>(luaL_checkudata(L, i, ENTITY)); }

Entity& checkEntity(lua_State* L, int i = 1) {
    Entity* e = engineOf(L).get(entityId(L, i));
    if (!e) luaL_error(L, "entity was destroyed");
    return *e;
}

void pushEntity(lua_State* L, int id) {
    *static_cast<int*>(lua_newuserdatauv(L, sizeof(int), 0)) = id;
    luaL_setmetatable(L, ENTITY);
}

float num(lua_State* L, int i) { return static_cast<float>(luaL_checknumber(L, i)); }
Vector3 vec(lua_State* L, int i) { return {num(L, i), num(L, i + 1), num(L, i + 2)}; }

int pushVec(lua_State* L, Vector3 v) {
    lua_pushnumber(L, v.x);
    lua_pushnumber(L, v.y);
    lua_pushnumber(L, v.z);
    return 3;
}

unsigned char channel(float v) { return static_cast<unsigned char>(v < 0 ? 0 : v > 255 ? 255 : v); }

// Read t[name] as a list of numbers into out; missing values keep defaults.
void readList(lua_State* L, int t, const char* name, float* out, int n) {
    if (lua_getfield(L, t, name) == LUA_TTABLE) {
        for (int i = 0; i < n; i++) {
            if (lua_rawgeti(L, -1, i + 1) == LUA_TNUMBER) out[i] = static_cast<float>(lua_tonumber(L, -1));
            lua_pop(L, 1);
        }
    }
    lua_pop(L, 1);
}

std::string readString(lua_State* L, int t, const char* name, const char* fallback) {
    lua_getfield(L, t, name);
    std::string s = lua_isstring(L, -1) ? lua_tostring(L, -1) : fallback;
    lua_pop(L, 1);
    return s;
}

// Turns C++ exceptions (missing files etc.) into normal Lua errors.
template <lua_CFunction F>
int safe(lua_State* L) {
    try {
        return F(L);
    } catch (const std::exception& ex) {
        return luaL_error(L, "%s", ex.what());
    }
}

// ---- world ----
int l_spawn(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    Entity e;

    std::string shape = readString(L, 1, "shape", "cube");
    if (shape == "cube") e.shape = Shape::Cube;
    else if (shape == "sphere") e.shape = Shape::Sphere;
    else if (shape == "plane") e.shape = Shape::Plane;
    else if (shape == "model") e.shape = Shape::Model;
    else return luaL_error(L, "unknown shape '%s'", shape.c_str());

    std::string body = readString(L, 1, "body", "static");
    if (body == "static") e.body = Body::Static;
    else if (body == "dynamic") e.body = Body::Dynamic;
    else if (body == "none") e.body = Body::None;
    else return luaL_error(L, "unknown body '%s'", body.c_str());

    readList(L, 1, "pos", &e.pos.x, 3);
    readList(L, 1, "size", &e.size.x, 3);
    float c[4] = {255, 255, 255, 255};
    readList(L, 1, "color", c, 4);
    e.color = {channel(c[0]), channel(c[1]), channel(c[2]), channel(c[3])};

    e.tag = readString(L, 1, "tag", "");
    e.model = readString(L, 1, "model", "");
    e.texture = readString(L, 1, "texture", "");
    if (lua_getfield(L, 1, "solid") != LUA_TNIL) e.solid = lua_toboolean(L, -1);
    lua_pop(L, 1);

    pushEntity(L, engineOf(L).spawn(e));
    return 1;
}

int l_find(lua_State* L) {  // find(tag) -> array of entities
    const char* tag = luaL_checkstring(L, 1);
    lua_newtable(L);
    int n = 0;
    for (auto& [id, e] : engineOf(L).entities) {
        if (e.tag != tag) continue;
        pushEntity(L, id);
        lua_rawseti(L, -2, ++n);
    }
    return 1;
}

// ---- entity methods ----
int e_pos(lua_State* L) { return pushVec(L, checkEntity(L).pos); }
int e_set_pos(lua_State* L) { checkEntity(L).pos = vec(L, 2); return 0; }
int e_vel(lua_State* L) { return pushVec(L, checkEntity(L).vel); }
int e_set_vel(lua_State* L) { checkEntity(L).vel = vec(L, 2); return 0; }
int e_set_size(lua_State* L) { checkEntity(L).size = vec(L, 2); return 0; }
int e_set_yaw(lua_State* L) { checkEntity(L).yaw = num(L, 2); return 0; }
int e_set_color(lua_State* L) {
    checkEntity(L).color = {channel(num(L, 2)), channel(num(L, 3)), channel(num(L, 4)), 255};
    return 0;
}
int e_on_ground(lua_State* L) { lua_pushboolean(L, checkEntity(L).onGround); return 1; }
int e_tag(lua_State* L) { lua_pushstring(L, checkEntity(L).tag.c_str()); return 1; }
int e_touching(lua_State* L) {
    lua_pushboolean(L, engineOf(L).touching(entityId(L, 1), entityId(L, 2)));
    return 1;
}
int e_alive(lua_State* L) { lua_pushboolean(L, engineOf(L).get(entityId(L, 1)) != nullptr); return 1; }
int e_destroy(lua_State* L) { engineOf(L).destroy(entityId(L, 1)); return 0; }

// ---- input ----
int keyCode(lua_State* L, int i) {
    const char* k = luaL_checkstring(L, i);
    if (std::strlen(k) == 1) {
        char c = k[0];
        if (c >= 'a' && c <= 'z') return KEY_A + (c - 'a');
        if (c >= '0' && c <= '9') return KEY_ZERO + (c - '0');
    }
    struct { const char* name; int key; } keys[] = {
        {"space", KEY_SPACE},   {"enter", KEY_ENTER}, {"escape", KEY_ESCAPE},
        {"shift", KEY_LEFT_SHIFT}, {"ctrl", KEY_LEFT_CONTROL}, {"tab", KEY_TAB},
        {"up", KEY_UP},         {"down", KEY_DOWN},   {"left", KEY_LEFT}, {"right", KEY_RIGHT}};
    for (auto& e : keys)
        if (std::strcmp(k, e.name) == 0) return e.key;
    return luaL_error(L, "unknown key '%s'", k);
}
int l_key_down(lua_State* L) { lua_pushboolean(L, IsKeyDown(keyCode(L, 1))); return 1; }
int l_key_pressed(lua_State* L) { lua_pushboolean(L, IsKeyPressed(keyCode(L, 1))); return 1; }
int l_mouse_down(lua_State* L) {  // 1 = left, 2 = right
    lua_pushboolean(L, IsMouseButtonDown(luaL_optinteger(L, 1, 1) == 2 ? MOUSE_BUTTON_RIGHT : MOUSE_BUTTON_LEFT));
    return 1;
}
int l_mouse_delta(lua_State* L) {
    Vector2 d = GetMouseDelta();
    lua_pushnumber(L, d.x);
    lua_pushnumber(L, d.y);
    return 2;
}

// ---- camera, look, sound, ui ----
int l_camera(lua_State* L) {
    engineOf(L).camera.position = vec(L, 1);
    engineOf(L).camera.target = vec(L, 4);
    return 0;
}
int l_gravity(lua_State* L) { engineOf(L).gravity = num(L, 1); return 0; }
int l_sky(lua_State* L) {
    engineOf(L).sky = {channel(num(L, 1)), channel(num(L, 2)), channel(num(L, 3)), 255};
    return 0;
}
int l_play_sound(lua_State* L) { engineOf(L).playSound(luaL_checkstring(L, 1)); return 0; }
int l_draw_text(lua_State* L) {
    DrawText(luaL_checkstring(L, 1), static_cast<int>(num(L, 2)), static_cast<int>(num(L, 3)),
             static_cast<int>(luaL_optnumber(L, 4, 20)), BLACK);
    return 0;
}
int l_quit(lua_State* L) { scriptOf(L).wantsQuit = true; return 0; }

int traceback(lua_State* L) {
    luaL_traceback(L, L, lua_tostring(L, 1), 1);
    return 1;
}
}  // namespace

void Script::registerApi() {
    static const luaL_Reg methods[] = {
        {"pos", e_pos},           {"set_pos", e_set_pos},     {"velocity", e_vel},
        {"set_velocity", e_set_vel}, {"set_size", e_set_size}, {"set_yaw", e_set_yaw},
        {"set_color", e_set_color}, {"on_ground", e_on_ground}, {"tag", e_tag},
        {"touching", e_touching}, {"alive", e_alive},         {"destroy", e_destroy},
        {nullptr, nullptr}};
    static const luaL_Reg globals[] = {
        {"spawn", safe<l_spawn>},       {"find", l_find},           {"key_down", l_key_down},
        {"key_pressed", l_key_pressed}, {"mouse_down", l_mouse_down},
        {"mouse_delta", l_mouse_delta}, {"camera", l_camera}, {"set_gravity", l_gravity},
        {"set_sky", l_sky},       {"play_sound", safe<l_play_sound>}, {"draw_text", l_draw_text},
        {"quit", l_quit},         {nullptr, nullptr}};

    luaL_newmetatable(L, ENTITY);
    lua_newtable(L);
    lua_pushlightuserdata(L, &engine);
    lua_pushlightuserdata(L, this);
    luaL_setfuncs(L, methods, 2);
    lua_setfield(L, -2, "__index");
    lua_pop(L, 1);

    lua_pushglobaltable(L);
    lua_pushlightuserdata(L, &engine);
    lua_pushlightuserdata(L, this);
    luaL_setfuncs(L, globals, 2);
    lua_pop(L, 1);
}

// Calls the function sitting under `args` arguments, keeping any error text.
bool Script::call(int args) {
    int base = lua_gettop(L) - args;
    lua_pushcfunction(L, traceback);
    lua_insert(L, base);
    int status = lua_pcall(L, args, 0, base);
    if (status != LUA_OK) {
        const char* msg = lua_tostring(L, -1);
        error = msg ? msg : "unknown script error";
        TraceLog(LOG_ERROR, "SCRIPT: %s", error.c_str());
        lua_pop(L, 1);
    }
    lua_remove(L, base);
    return status == LUA_OK;
}

bool Script::load(const std::string& path) {
    close();
    error.clear();
    engine.clear();

    L = luaL_newstate();
    luaL_openlibs(L);
    registerApi();
    luaL_dostring(L, "package.path = 'scripts/?.lua;' .. package.path");

    if (luaL_loadfile(L, path.c_str()) != LUA_OK) {
        error = lua_tostring(L, -1);
        TraceLog(LOG_ERROR, "SCRIPT: %s", error.c_str());
        lua_pop(L, 1);
        return false;
    }
    if (!call(0)) return false;

    if (lua_getglobal(L, "start") == LUA_TFUNCTION) return call(0);
    lua_pop(L, 1);
    return true;
}

void Script::update(float dt) {
    if (!L || !error.empty()) return;
    if (lua_getglobal(L, "update") == LUA_TFUNCTION) {
        lua_pushnumber(L, dt);
        call(1);
    } else {
        lua_pop(L, 1);
    }
}

void Script::drawUi() {
    if (!L || !error.empty()) return;
    if (lua_getglobal(L, "draw_ui") == LUA_TFUNCTION) call(0);
    else lua_pop(L, 1);
}

void Script::close() {
    if (L) lua_close(L);
    L = nullptr;
}
