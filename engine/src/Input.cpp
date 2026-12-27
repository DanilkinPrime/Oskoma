#include "oskoma/Input.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <array>

namespace oskoma {
namespace {

template <int N>
struct Buttons {
    std::array<bool, N> down{}, pressed{}, released{};

    void Set(int code, int action) {
        if (code < 0 || code >= N) return;
        if (action == GLFW_PRESS)   { down[code] = true;  pressed[code] = true; }
        if (action == GLFW_RELEASE) { down[code] = false; released[code] = true; }
    }
    void NewFrame() { pressed.fill(false); released.fill(false); }
    static bool Get(const std::array<bool, N>& a, int code) { return code >= 0 && code < N && a[code]; }
};

Buttons<GLFW_KEY_LAST + 1> s_keys;
Buttons<GLFW_MOUSE_BUTTON_LAST + 1> s_mouse;
glm::vec2 s_position{0.0f};
glm::vec2 s_delta{0.0f};
float s_scroll = 0.0f;
bool s_hasPosition = false;

} // namespace

void Input::Attach(GLFWwindow* window) {
    s_keys = {};
    s_mouse = {};
    s_hasPosition = false;

    glfwSetKeyCallback(window, [](GLFWwindow*, int key, int, int action, int) { s_keys.Set(key, action); });
    glfwSetMouseButtonCallback(window, [](GLFWwindow*, int button, int action, int) { s_mouse.Set(button, action); });
    glfwSetScrollCallback(window, [](GLFWwindow*, double, double y) { s_scroll += static_cast<float>(y); });
    glfwSetCursorPosCallback(window, [](GLFWwindow*, double x, double y) {
        const glm::vec2 position(static_cast<float>(x), static_cast<float>(y));
        if (s_hasPosition) s_delta += position - s_position;   // no jump on the first event
        s_position = position;
        s_hasPosition = true;
    });
}

void Input::NewFrame() {
    s_keys.NewFrame();
    s_mouse.NewFrame();
    s_delta = glm::vec2(0.0f);
    s_scroll = 0.0f;
}

bool Input::IsKeyDown(int key)            { return s_keys.Get(s_keys.down, key); }
bool Input::WasKeyPressed(int key)        { return s_keys.Get(s_keys.pressed, key); }
bool Input::WasKeyReleased(int key)       { return s_keys.Get(s_keys.released, key); }
bool Input::IsMouseDown(int button)       { return s_mouse.Get(s_mouse.down, button); }
bool Input::WasMousePressed(int button)   { return s_mouse.Get(s_mouse.pressed, button); }
bool Input::WasMouseReleased(int button)  { return s_mouse.Get(s_mouse.released, button); }
glm::vec2 Input::MousePosition()          { return s_position; }
glm::vec2 Input::MouseDelta()             { return s_delta; }
float Input::ScrollDelta()                { return s_scroll; }

} // namespace oskoma
