#pragma once
#include <string>
#include <vector>

struct GLFWwindow;

namespace oskoma {

struct WindowConfig {
    std::string title = "Oskoma";
    int width = 1280;
    int height = 720;
    bool vsync = true;
    bool fullscreen = false;
};

// Derive your game from this class and call Run().
class Application {
public:
    explicit Application(WindowConfig config = {});
    virtual ~Application() = default;

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    // Returns a process exit code.
    int Run();

protected:
    virtual bool Init() { return true; }
    virtual void Update(float deltaTime) { (void)deltaTime; }
    virtual void Render() {}
    // Files dragged from the desktop onto the window (UTF-8 paths).
    virtual void OnFilesDropped(const std::vector<std::string>& paths) { (void)paths; }
    virtual void Shutdown() {}   // the OpenGL context is still alive here

    void Quit();
    GLFWwindow* NativeWindow() const { return m_window; }
    void SetTitle(const std::string& title);
    void SetCursorCaptured(bool captured);
    int Width() const { return m_width; }    // window size (same units as the mouse)
    int Height() const { return m_height; }

private:
    bool CreateMainWindow();

    WindowConfig m_config;
    GLFWwindow* m_window = nullptr;
    int m_width = 0;
    int m_height = 0;
};

} // namespace oskoma
