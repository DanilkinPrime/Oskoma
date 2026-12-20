# VkEngine

A small C++17 3D engine rendering with Vulkan: a ground plane and several
textured, rotating cubes lit by an ambient term, a directional ("sun")
light and a point light, viewed through a free-fly camera.

## Features

- Vulkan 1.2 renderer: instance/device setup with validation layers in
  debug builds, swapchain with depth buffer, render pass, graphics
  pipeline, double-buffered frames in flight, swapchain recreation on
  resize.
- Mesh loading via [tinyobjloader](https://github.com/tinyobjloader/tinyobjloader)
  (`Model::createFromFile`), plus built-in cube/plane primitives.
- Textures loaded with [stb_image](https://github.com/nothings/stb),
  combined image samplers bound per-object.
- Phong-style lighting (ambient + directional + point light with
  inverse-square falloff) computed in the fragment shader.
- Free-fly camera: `WASD` to move, `Q`/`E` for down/up, hold the
  **right mouse button** and drag to look around, `Shift` to move faster.
- Multiple independent game objects, each with its own transform and
  texture, driven by push constants per draw call.

## Project layout

```
include/engine/   Engine headers (Device, SwapChain, Pipeline, Renderer,
                   Model, Texture, Camera, GameObject, Descriptors, Buffer,
                   Window)
src/              Matching .cpp implementations + main.cpp (the demo app)
shaders/          GLSL sources (shader.vert / shader.frag), compiled to
                   SPIR-V at build time
assets/           Models and textures (empty by default; see below)
.github/workflows/build.yml   Windows CI build, uploads the binary
```

## Building locally (Windows)

Prerequisites:
- Visual Studio 2022 (Desktop development with C++) or another MSVC
  toolchain
- [CMake](https://cmake.org/) 3.20+
- The [Vulkan SDK](https://vulkan.lunarg.com/) (provides `glslc` and the
  Vulkan loader/headers)
- Git (needed so CMake can fetch GLFW, GLM, tinyobjloader and stb at
  configure time)

```powershell
cmake -B build -S .
cmake --build build --config Release
```

The executable is written to `build\Release\VkEngine.exe`, with the
`assets` and `shaders` folders copied alongside it so it runs standalone
from that directory.

Building on Linux or macOS works the same way (`find_package(Vulkan)` and
glslc discovery are cross-platform), though the CI workflow here only
builds Windows.

## Adding your own models/textures

Drop a `.obj` file in `assets/models/` and an image in
`assets/textures/`, then load them in `App::loadGameObjects()`
(in `src/main.cpp`):

```cpp
auto myModel = Model::createFromFile(device_, ENGINE_ASSET_DIR "models/my_model.obj");
auto myTexture = std::make_shared<Texture>(device_, ENGINE_ASSET_DIR "textures/my_texture.png");
```

## Continuous Integration

`.github/workflows/build.yml` runs on every push/PR to `main` (and can be
triggered manually):

1. Checks out the repo.
2. Installs the Vulkan SDK via `jakoch/install-vulkan-sdk-action`.
3. Configures and builds the project in Release mode with MSVC.
4. Uploads the built `VkEngine.exe` (with its `assets`/`shaders`
   folders) as a workflow artifact, downloadable from the Actions run
   summary for 14 days.

## Known limitations / next steps

- No mipmaps on textures yet (single mip level).
- No shadow mapping — the point/directional lights don't cast shadows.
- `assets/models` and `assets/textures` ship empty; the demo scene uses
  procedurally generated cube/plane meshes and solid-color textures so
  it runs with zero external assets.
- Only tested against an NVIDIA/AMD/Intel desktop-class GPU path;
  software Vulkan (e.g. SwiftShader/lavapipe on a CI runner with no GPU)
  will build and may run headless-fail at device creation if no Vulkan
  device is present at all — see the CI notes below.

### A note on CI and GPUs

GitHub-hosted Windows runners have no GPU, and this workflow only
**builds** the project (it does not run it) for that reason — actually
launching `VkEngine.exe` on such a runner would fail at
`vkCreatePhysicalDevice` enumeration with no suitable GPU found, since
there's no real or software Vulkan ICD installed. The Vulkan SDK's
validation layers and headers are still enough for `glslc` shader
compilation and compiling/linking against `vulkan-1.lib`, which is all
the build itself needs.
