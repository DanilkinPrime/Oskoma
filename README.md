# Oskoma

A small C++17 / OpenGL 3.3 engine.

## Writing scripts

```csharp
public class Enemy : Script
{
    [Export(0, 100)] public int Health = 30;   // slider in the Inspector
    [Export] public float Respawn = 3;

    public void TakeDamage(int amount)          // any script can call this
    {
        Health -= amount;
        if (Health <= 0) GameObject.Destroy();
    }

    public override void OnCreate() =>
        InvokeRepeating(() => Log.Info("still here"), 2, 2);

    public override void OnCollisionEnter(GameObject other) =>
        other.GetScript<Player>()?.Hurt(1);     // your own method on Player
}
```

- **Other scripts:** `other.GetScript<T>()`, `GameObject.FindScript<T>()`,
  `GameObject.Find("name")`. All scripts exist before the first `OnCreate`.
- **Events:** `OnCollisionEnter(other)`, `OnCollision(other, speed)`,
  `OnTriggerEnter(other)`, `OnClick()`. For a trigger, set **Physics** to
  **Trigger**. Only dynamic bodies set it off, and rays pass through it.
- **Inspector fields:** `[Export]` on a `float`, `int`, `bool`, `string` or
  `Vector3`. Only values you change are saved; **Reset** returns to the code's value.
- **Timers:** `Invoke(action, seconds)`, `InvokeRepeating(action, delay, interval)`
  and `StartCoroutine(...)` with `yield return new WaitForSeconds(1)`. Keep the
  returned `GameTimer` to `Cancel()` it. Timers stop with their object.
- **Spawning:** `GameObject.Clone(position)` copies an object with its script.
- **Errors:** a script that throws is disabled and the **Console** panel shows
  the file and line. Compile errors appear there too.

## Export the game

The `player` target is the game without the editor. Its name comes from the title
in `sandbox/assets/game.json` (edit it in **File > Game settings**, then **Save
settings**). It opens the **start scene** and plays it immediately.

**With GitHub Actions:** push the project to GitHub, open **Actions > Build game**,
pick the latest run and download **game-windows**. Unzip it and run
`OskomaDemo.exe`. The export includes the .NET runtime, so players don't install
.NET. `game-linux` and `game-macos` are `.tar.gz` files.

The same run has **engine-windows**: the editor. Unzip it and run
`OskomaEditor.exe`. It edits the `assets` folder next to it, so to export what
you made, copy that folder over `sandbox/assets` and push. Changing C# scripts
with hot reload needs the source code and the .NET SDK.

Push a tag to also publish the downloads on the Releases page:

    git tag v1.0
    git push origin v1.0

**On your own computer:**

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release
    cmake --install build --config Release --component game --prefix dist

Ship the whole `dist` folder, not only the executable. On Windows, messages from
the game go to `log.txt` next to it. The `.exe` is not code signed, so Windows
SmartScreen may warn the first time. Every file in `sandbox/assets` is included.

## GUI maker

Use the **UI** menu to add a Panel, Text, Button or Image.

- Drag an element in the viewport to move it; drag its corner square to resize.
  Hold Ctrl to snap to 8 px. Arrow keys nudge by 1 px.
- **Anchor** keeps an element attached to a corner, edge or the center when the
  window size changes. Offset and size are in pixels.
- **Bring forward / Send back** changes what is drawn on top.
- To use another font, replace `assets/fonts/ui.ttf`.

To make a button do something, give it a C# script:

```csharp
public class PlayButton : Script
{
    public override void OnClick() => Engine.LoadScene("main");
}
```

Press **Play** (or restart, if hot reload is off) and click it. Also available:
`Engine.Quit()`, `GameObject.Find("Hits").Text = "..."`, `.Visible`,
`Camera.Position` and `Camera.LookAt()`.

## Build

Needs CMake 3.20+, Git, the .NET 10 SDK, a C++17 compiler and an internet connection for the first
configure (GLFW, GLM, stb, miniaudio, Jolt Physics, Dear ImGui, ImGuizmo, tinygltf,
tinyobjloader and nlohmann/json are downloaded automatically).

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release
    ./build/sandbox                  # Linux / macOS
    build\Release\sandbox.exe        # Windows (Visual Studio)

Ubuntu/Debian packages:

    sudo apt install build-essential cmake git libgl1-mesa-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libxext-dev

## Editor

The `sandbox` program is the editor: **Hierarchy**, **Viewport** and **Inspector**
panels that can be dragged and docked.

| Input | Action |
|---|---|
| Left click | Select an object |
| W / E / R | Move / rotate / scale gizmo (3D objects) |
| Hold right mouse + W A S D, Q E | Fly the camera |
| Mouse wheel | Move forward / back |
| Ctrl+D, Delete | Duplicate, delete |
| Ctrl+S | Save the scene |
| Play button | Run physics and C# scripts |
| Stop button or Esc | Restore the scene as it was before Play |
| F (during Play) | Throw a cube |
| Arrow keys (during Play) | Move the sprite (`Player.cs`) |
| I J K L, H (during Play) | Roll the ball, jump (`Ball.cs`) |
| G (during Play) | Push what is in the middle of the view (`Laser.cs`) |

There is no undo yet, and closing the window does not ask about unsaved changes
(the title shows `*` when there are some).

## Scenes and models

Scenes are JSON files in `sandbox/assets/scenes/`; `main.json` opens at start.
To open or save another one, type its name under **File > Scene name**.

Put `.glb`, `.gltf` or `.obj` files in `sandbox/assets/models/` and pick them under
**Add > Model**. Imports are centered and scaled to fit 1 unit; use Scale to resize.
Supported: static triangles, base color and base color texture. Not supported:
animation, skinning, normal maps. Colliders are boxes around the model.

## Layout

    engine/include/oskoma/   public headers
    engine/src/              implementation
    sandbox/                 editor, C# scripts and assets
    external/glad/           OpenGL 3.3 core loader (generated with glad2)

## Sky, fog and images

Click empty space in the viewport to edit them in the Inspector. They are saved
with the scene.

- **Sky:** a color gradient with a sun, or a 360 degree panorama image (2:1).
- **Fog:** color, density and start distance. It affects 3D objects and the horizon,
  not sprites.
- **Images:** drop `.png` / `.jpg` files onto the window to copy them into
  `assets/textures/`, then pick them as an object's **Texture** (with tiling) or
  **Sprite**, or as the sky panorama. Models can be dropped too; drop an `.obj`
  together with its `.mtl` and images. Existing files are never overwritten.

## Shadows and post-processing

Settings are in the Inspector when nothing is selected, and saved with the scene.

- **Shadows:** one shadow map for the sun. **Area size** is how far around the view
  gets shadows; smaller is sharper. Objects with **Glow** cast none.
- **Bloom:** pixels brighter than **Threshold** glow. Give an object **Glow** to make
  it a visible light source (it does not light other objects).
- **ACES tone mapping** and **Exposure** shape the final colors. Sprites are drawn
  afterwards and keep their exact colors.

## Physics from C#

Colliders are boxes, spheres or upright capsules. In scripts:

| | |
|---|---|
| Transform | `Position`, `Rotation`, `SetEulerAngles`, `Rotate`, `LookAt`, `Forward` / `Right` / `Up`, `Scale` (read-only) |
| Physics | `Velocity`, `AngularVelocity`, `AddImpulse`, `AddForce`, `OnCollision` |
| World | `Physics.Raycast`, `Camera.Position`, `Camera.Forward`, `Time.DeltaTime` |

A sphere collider uses the largest scale axis, so keep spheres evenly scaled.

## Objects, physics and sound

A `GameObject` is plain data (transform, model or sprite, color, script, physics),
which is what gets saved. `Scene::Start()` creates the physics bodies and
`Scene::Stop()` removes them.

## C# scripting

Game code lives in `sandbox/scripts/` and compiles to `Game.dll`. Derive from
`Script`, override `OnCreate` / `OnUpdate`, and name the class on an object:

```cpp
object.script = "Sandbox.Player";
```

In the editor, choose it under **Inspector > C# script**.

Save a `.cs` file while the game runs and the engine rebuilds and reloads it
(watch the console). If the build fails, the old code keeps running. After a
reload, C# fields start fresh and `OnCreate` runs again; object positions, which
live in C++, are kept.

To add an internal call, add the function and its `NativeApi` entry in
`engine/src/ScriptEngine.cpp`, then the matching entry, in the same order, in
`managed/Oskoma.ScriptCore/Native.cs`. Rebuild the engine; this part does not hot reload.

A packaged build needs the .NET 10 runtime (or newer) on the player's computer.

## Notes

- Applications override `Init`, `Update(deltaTime)`, `Render` and `Shutdown`.
- `deltaTime` is in seconds and capped at 0.1.
- The editor uses `sandbox/assets/` when it exists, otherwise `assets/` next to the program.
- `.github/workflows/build.yml` builds Linux, Windows and macOS packages on each push
  and pull request. Download them from the run page under **Actions > Artifacts**.
- `SpriteRenderer` issues one draw call per sprite. Add batching when you have thousands.
