#pragma once
#include <glm/vec2.hpp>

struct GLFWwindow;

namespace oskoma {

// Keys and buttons use GLFW codes (GLFW_KEY_W, GLFW_MOUSE_BUTTON_LEFT, ...).
class Input {
public:
    static bool IsKeyDown(int key);        // held
    static bool WasKeyPressed(int key);    // went down this frame
    static bool WasKeyReleased(int key);   // went up this frame

    static bool IsMouseDown(int button);
    static bool WasMousePressed(int button);
    static bool WasMouseReleased(int button);

    static glm::vec2 MousePosition();      // window coords, origin top-left
    static glm::vec2 MouseDelta();         // movement this frame
    static float ScrollDelta();            // wheel movement this frame

private:
    friend class Application;
    static void Attach(GLFWwindow* window);
    static void NewFrame();                // call before polling events
};

} // namespace oskoma
