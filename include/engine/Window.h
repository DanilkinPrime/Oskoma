#pragma once

#include <vulkan/vulkan.h>
#define GLFW_INCLUDE_VULKAN
#define GLFW_INCLUDE_NONE  // we only ever use Vulkan; never pull in OpenGL headers
#include <GLFW/glfw3.h>

#include <string>

namespace engine {

// Thin wrapper around a GLFW window plus the keyboard/mouse state the
// Camera needs for free-fly movement.
class Window {
public:
    Window(int width, int height, std::string title);
    ~Window();

    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    bool shouldClose() const { return glfwWindowShouldClose(window_); }
    bool wasResized() const { return framebufferResized_; }
    void resetResizedFlag() { framebufferResized_ = false; }

    VkExtent2D extent() const {
        return {static_cast<uint32_t>(width_), static_cast<uint32_t>(height_)};
    }

    GLFWwindow* handle() const { return window_; }

    void createSurface(VkInstance instance, VkSurfaceKHR* surface);

    // Input helpers used by Camera.
    bool isKeyDown(int key) const;
    bool isMouseButtonDown(int button) const;
    void cursorPosition(double& x, double& y) const;
    void setCursorCaptured(bool captured);

private:
    static void framebufferResizeCallback(GLFWwindow* window, int width, int height);

    int width_;
    int height_;
    std::string title_;
    GLFWwindow* window_ = nullptr;
    bool framebufferResized_ = false;
};

}  // namespace engine
