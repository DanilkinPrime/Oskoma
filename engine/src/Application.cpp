#include "oskoma/Application.h"
#include "oskoma/Input.h"

#include <glad/gl.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cstdio>
#include <utility>

namespace oskoma {

Application::Application(WindowConfig config) : m_config(std::move(config)) {}

bool Application::CreateMainWindow() {
    glfwSetErrorCallback([](int code, const char* message) {
        std::fprintf(stderr, "[GLFW %d] %s\n", code, message);
    });
    if (!glfwInit()) return false;

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    GLFWmonitor* monitor = nullptr;
    int width = m_config.width, height = m_config.height;
    if (m_config.fullscreen && (monitor = glfwGetPrimaryMonitor()) != nullptr) {
        const GLFWvidmode* mode = glfwGetVideoMode(monitor);   // the desktop's resolution
        width = mode->width;
        height = mode->height;
    }
    m_window = glfwCreateWindow(width, height, m_config.title.c_str(), monitor, nullptr);
    if (!m_window) return false;

    glfwMakeContextCurrent(m_window);
    if (!gladLoadGL(glfwGetProcAddress)) {
        std::fprintf(stderr, "Failed to load OpenGL functions\n");
        return false;
    }
    glfwSwapInterval(m_config.vsync ? 1 : 0);
    Input::Attach(m_window);
    glfwSetWindowUserPointer(m_window, this);
    glfwSetDropCallback(m_window, [](GLFWwindow* window, int count, const char** paths) {
        static_cast<Application*>(glfwGetWindowUserPointer(window))
            ->OnFilesDropped(std::vector<std::string>(paths, paths + count));
    });
    return true;
}

int Application::Run() {
    const bool ready = CreateMainWindow();
    const bool started = ready && (glfwGetWindowSize(m_window, &m_width, &m_height), Init());

    if (started) {
        double previous = glfwGetTime();
        while (!glfwWindowShouldClose(m_window)) {
            const double now = glfwGetTime();
            // Clamp so a breakpoint or window drag doesn't teleport objects.
            const float deltaTime = static_cast<float>(std::min(now - previous, 0.1));
            previous = now;

            Input::NewFrame();
            glfwPollEvents();
            glfwGetWindowSize(m_window, &m_width, &m_height);

            Update(deltaTime);

            int framebufferWidth = 0, framebufferHeight = 0;
            glfwGetFramebufferSize(m_window, &framebufferWidth, &framebufferHeight);
            if (framebufferWidth == 0 || framebufferHeight == 0) {   // minimized
                glfwWaitEventsTimeout(0.1);
                continue;
            }
            glViewport(0, 0, framebufferWidth, framebufferHeight);
            glClearColor(0.08f, 0.09f, 0.12f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            Render();
            glfwSwapBuffers(m_window);
        }
    }

    // Also runs after a failed Init(), so partly created resources are released.
    if (ready) Shutdown();
    if (m_window) glfwDestroyWindow(m_window);
    m_window = nullptr;
    glfwTerminate();
    return started ? 0 : 1;
}

void Application::Quit() { glfwSetWindowShouldClose(m_window, GLFW_TRUE); }

void Application::SetTitle(const std::string& title) { glfwSetWindowTitle(m_window, title.c_str()); }

void Application::SetCursorCaptured(bool captured) {
    glfwSetInputMode(m_window, GLFW_CURSOR, captured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
}

} // namespace oskoma
