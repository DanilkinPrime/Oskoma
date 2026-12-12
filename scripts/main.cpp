// Usage: engine [script.lua] [--frames N] [--screenshot file.png]
#include <algorithm>
#include <cstdlib>
#include <string>

#include "engine.hpp"
#include "raylib.h"
#include "rlgl.h"
#include "script.hpp"

int main(int argc, char** argv) {
    std::string scriptPath = "scripts/main.lua", screenshot;
    int frames = 0;  // 0 = run until the window is closed
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--frames" && i + 1 < argc) frames = std::atoi(argv[++i]);
        else if (a == "--screenshot" && i + 1 < argc) screenshot = argv[++i];
        else scriptPath = a;
    }

    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);
    InitWindow(1280, 720, "MiniEngine");
    if (!IsWindowReady()) return 1;
    InitAudioDevice();
    SetTargetFPS(60);
    SetExitKey(KEY_NULL);

    // Allow starting the program from any folder (e.g. double-click).
    if (!FileExists(scriptPath.c_str())) ChangeDirectory(GetApplicationDirectory());

    int exitCode = 0;
    {
        Engine engine;
        engine.init();
        Script script(engine);
        script.load(scriptPath);
        long modified = GetFileModTime(scriptPath.c_str());

        int frame = 0;
        while (!WindowShouldClose() && !script.wantsQuit) {
            // Hot reload: save the script (or press F5) to restart the game.
            long now = GetFileModTime(scriptPath.c_str());
            if (IsKeyPressed(KEY_F5) || (now != 0 && now != modified)) {
                modified = now;
                script.load(scriptPath);
            }

            // Fixed dt in test mode so results do not depend on machine speed.
            float dt = frames ? 1.0f / 60 : std::min(GetFrameTime(), 0.05f);
            script.update(dt);
            if (script.error.empty()) engine.step(dt);

            BeginDrawing();
            ClearBackground(engine.sky);
            engine.render();
            script.drawUi();
            if (!script.error.empty()) {
                DrawRectangle(0, 0, GetScreenWidth(), 220, Fade(BLACK, 0.85f));
                DrawText("Script error - fix the file and save, or press F5", 16, 16, 20, RED);
                DrawText(script.error.c_str(), 16, 52, 18, RAYWHITE);
            }

            bool last = frames && ++frame >= frames;
            if (last && !screenshot.empty()) {
                rlDrawRenderBatchActive();
                Image shot = LoadImageFromScreen();
                if (!ExportImage(shot, screenshot.c_str())) exitCode = 1;
                UnloadImage(shot);
            }
            EndDrawing();
            if (last) break;
        }
        // In test mode a script error fails the run (used by CI).
        if (frames && !script.error.empty()) exitCode = 1;
        script.close();
        engine.shutdown();
    }
    CloseAudioDevice();
    CloseWindow();
    return exitCode;
}
