# MiniEngine

A small 3D game engine in C++17. You write games in Lua; no C++ rebuild needed.
Uses [raylib](https://github.com/raysan5/raylib) (window, rendering, audio) and
[Lua 5.4](https://www.lua.org). CMake downloads both automatically.

## Get a build from GitHub
1. Create a new repository and upload these files (keep the `.github` folder):

       git init
       git add .
       git commit -m "MiniEngine"
       git branch -M main
       git remote add origin https://github.com/YOUR_NAME/YOUR_REPO.git
       git push -u origin main

2. Open the **Actions** tab, pick the latest run, and download the zip for your system.
3. To publish a Release: `git tag v1.0 && git push origin v1.0`

## Build on your PC
Needs CMake 3.20+, Git, and a C++ compiler (Visual Studio, GCC or Clang).

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release

Run `build/engine` (Windows: `build\Release\engine.exe`).
The build copies `scripts/` and `assets/` into `build/`. To edit scripts with
hot reload, run from the project folder so the originals are used:

    ./build/engine                  (Windows: .\build\Release\engine.exe)

On Linux install the packages listed in `.github/workflows/build.yml` first.

## Write a game
Edit `scripts/main.lua` and save: the game restarts immediately. Errors show on screen.

```lua
function start()
  spawn{ pos = {0, -0.5, 0}, size = {20, 1, 20}, color = {90, 170, 90} }
  player = spawn{ pos = {0, 3, 0}, color = {60, 110, 220}, body = "dynamic" }
end

function update(dt)
  local _, vy = player:velocity()
  local vx = 0
  if key_down("a") then vx = -5 end
  if key_down("d") then vx = 5 end
  if key_pressed("space") and player:on_ground() then vy = 10 end
  player:set_velocity(vx, vy, 0)
  camera(0, 8, 12, 0, 1, 0)
end
```

## Script API
| Function | What it does |
|---|---|
| `start()`, `update(dt)`, `draw_ui()` | Functions you define |
| `spawn{...}` | Create an object, returns an entity |
| `find(tag)` | List of entities with that tag |
| `key_down(k)`, `key_pressed(k)` | `"a"`-`"z"`, `"0"`-`"9"`, `"space"`, `"enter"`, `"escape"`, `"shift"`, `"ctrl"`, `"tab"`, arrows |
| `mouse_down(1 or 2)`, `mouse_delta()` | Left / right button, mouse movement |
| `camera(px,py,pz, tx,ty,tz)` | Camera position and look-at point |
| `set_gravity(y)`, `set_sky(r,g,b)` | World settings (default gravity -20) |
| `draw_text(text, x, y, size)` | Only inside `draw_ui` |
| `play_sound(file)` | Plays a file from `assets/` |
| `quit()` | Close the game |

`spawn` fields: `shape` (`cube`, `sphere`, `plane`, `model`), `pos`, `size`,
`color`, `body` (`static`, `dynamic`, `none`), `solid`, `tag`, `model`, `texture`.

Entity methods: `pos`, `set_pos`, `velocity`, `set_velocity`, `set_size`, `set_yaw`,
`set_color`, `on_ground`, `tag`, `touching(other)`, `alive`, `destroy`.

## Limits
- Collision uses axis-aligned boxes (spheres too); rotation is visual only.
- Moving (`dynamic`) objects collide with `static` ones, not with each other.
  Use `touching` for player/enemy hits.
- OBJ models must include UVs and normals; `.glb` is recommended.
- No editor, model animation or shadows.
