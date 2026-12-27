# Oskoma

A small C++17 / OpenGL 3.3 engine.

## Build

Needs CMake 3.20+, Git, a C++17 compiler and an internet connection for the first
configure (GLFW, GLM and stb are downloaded automatically).

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release
    ./build/sandbox                  # Linux / macOS
    build\Release\sandbox.exe        # Windows (Visual Studio)

Ubuntu/Debian packages:

    sudo apt install build-essential cmake git libgl1-mesa-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libxext-dev

## Demo controls

| Input | Action |
|---|---|
| W A S D, Q / E | Fly the 3D camera (down / up) |
| Hold right mouse | Look around |
| Arrow keys | Move the sprite |
| Left click | Stamp a sprite |
| Mouse wheel | Zoom the 2D camera |
| Space | Reset |
| Esc | Quit |

Frame time and FPS are shown in the window title.

## Layout

    engine/include/oskoma/   public headers
    engine/src/              implementation
    sandbox/                 demo game (class Game : public oskoma::Application)
    external/glad/           OpenGL 3.3 core loader (generated with glad2)

## Notes

- Game code overrides `Init`, `Update(deltaTime)`, `Render` and `Shutdown`.
- `deltaTime` is in seconds and capped at 0.1.
- The demo loads `assets/` from next to the executable; the build copies it there.
- `.github/workflows/build.yml` builds Linux, Windows and macOS packages on each push
  and pull request. Download them from the run page under **Actions > Artifacts**.
- `SpriteRenderer` issues one draw call per sprite. Add batching when you have thousands.
