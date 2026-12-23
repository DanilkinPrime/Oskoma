# Oskoma CI build fixes

This patch updates the CMake build and GitHub Actions workflow based on the uploaded repository archive.

## What changed

- GLAD now builds from the generated `src/glad.c` already committed in the repository. CI no longer runs the legacy Python GLAD generator.
- GLM is added from the repository's actual location: `Engine/Thirdparty/includes/glm`.
- GLFW 3.3.2, Assimp 5.0.1 and TinyXML2 8.0.0 are fetched with CMake FetchContent because their source/CMake directories were absent from the uploaded archive and there was no `.gitmodules` file.
- Engine dependencies are linked through `FractalEngine`, so Runtime and Editor only need to link that target.
- Windows CI explicitly configures the x64 Visual Studio platform.
- The CMake policy minimum is passed as one quoted argument on Windows and as one argument on Linux.
- The .NET host pack lookup selects `win-x64` or `linux-x64` for the workflow's x64 builds.

## Build note

The workflow needs network access during CMake configuration to download GLFW, Assimp and TinyXML2. The first run may take longer because those dependencies are compiled from source.

If you want to build without C# scripting, configure with `-DFRACTAL_CSHARP=OFF`.

This patch has not been validated by running the full GitHub Actions workflow; the next CI run is needed to expose any source-level compiler errors or further missing dependencies.
