# C# Scripting

This folder holds the C# side of Fractal Engine's scripting bridge.

```
Game/
  ScriptCore/   Fractal.ScriptCore - the managed API scripts are written against
  Scripts/      GameScripts - your own game scripts (PlayerController, RotateForever, ...)
```

## How it works

* The engine embeds .NET via `hostfxr` (see `Engine/Source/Core/Scripting/CSharp`) and loads
  `ScriptCore/bin/.../FractalScriptCore.dll` once at startup.
* Your scripts in `Scripts/` are compiled into `GameScripts.dll` and loaded into a collectible
  `AssemblyLoadContext`, which lets the Editor rebuild and reload them without restarting.
* Attach a script to an entity with the **C# Script** component in the Editor's component list,
  and pick a class from the dropdown (any class deriving from `ScriptableEntity`).

## Writing a script

```csharp
using Fractal.ScriptCore;

public class PlayerController : ScriptableEntity
{
    protected override void OnCreate()
    {
    }

    protected override void OnUpdate(float deltaTime)
    {
        if (Input.IsKeyDown(KeyCode.W))
            transform.Position += new Vector3(0, 0, 1) * deltaTime;
    }
}
```

Available from `ScriptableEntity`: `entity`, `transform` (`Position`/`Rotation`/`Scale`),
`EntityId`, and the lifecycle hooks `OnCreate()`, `OnUpdate(float deltaTime)`, `OnDestroy()`.
`Input.IsKeyDown` / `Input.IsMouseButtonDown` read live input state.

## Editor workflow

Open the **Scripts** panel to see every `.cs` file under `Scripts/`:

* Double-click a file to open it in your system's default editor.
* **Build && Reload Scripts** runs `dotnet build` on `GameScripts.csproj` and hot-swaps the
  resulting assembly into the running engine, so new/changed scripts and their public classes
  show up in the C# Script dropdown immediately.

Press **Play** in the toolbar to snapshot the current scene and start running scripts;
**Pause**/**Resume** stop and restart script and physics updates without losing state;
**Stop** restores the scene exactly as it was before Play.

## Requirements

Building `GameScripts`/`ScriptCore` (and the engine's embedded runtime) requires the
**.NET 8 SDK** on the machine that builds the project. If it isn't found at configure time,
CMake disables `FRACTAL_CSHARP` and the engine builds and runs without scripting support.
