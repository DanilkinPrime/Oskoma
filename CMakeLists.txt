cmake_minimum_required(VERSION 3.16 FATAL_ERROR)
project(Fractal)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED true)

if ("${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang")
    set(COMMON_CXX_FLAGS "${COMMON_CXX_FLAGS} -g3 -O0 -Wall -pedantic -Wextra -m64 -mavx2 -mfma -ffast-math")
elseif ("${CMAKE_CXX_COMPILER_ID}" STREQUAL "GNU")
    set(COMMON_CXX_FLAGS "${COMMON_CXX_FLAGS} -Wall -pedantic -Wextra -m64 -mavx2 -mfma -ffast-math")
elseif ("${CMAKE_CXX_COMPILER_ID}" STREQUAL "MSVC")
    set(COMMON_CXX_FLAGS "${COMMON_CXX_FLAGS} /std:c++17 /W4 /arch:AVX2 /fp:fast /MP /DNOMINMAX")
endif()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin/")

find_package(OpenGL REQUIRED)

add_subdirectory(Engine/Thirdparty/cmake/glad)
add_subdirectory(Engine/Thirdparty/cmake/glfw)
add_subdirectory(Engine/Thirdparty/cmake/glm)
add_subdirectory(Engine/Thirdparty/cmake/assimp)
add_subdirectory(Engine/Thirdparty/cmake/tinyxml2)

# ---------------------------------------------------------------------------
# C# scripting (embedded CoreCLR via hostfxr - see Engine/Source/Core/Scripting/CSharp)
# ---------------------------------------------------------------------------
option(FRACTAL_CSHARP "Embed .NET and build Game/ScriptCore + Game/Scripts for C# game scripting" ON)

if (FRACTAL_CSHARP)
    find_program(DOTNET_EXECUTABLE dotnet)

    if (NOT DOTNET_EXECUTABLE)
        message(WARNING "FRACTAL_CSHARP is ON but the 'dotnet' CLI was not found on PATH - "
            "install the .NET 8 SDK (https://dotnet.microsoft.com/download) or configure with "
            "-DFRACTAL_CSHARP=OFF. Disabling C# scripting for this configure.")
        set(FRACTAL_CSHARP OFF)
    endif()
endif()

if (FRACTAL_CSHARP)
    # Locate the "Microsoft.NETCore.App.Host.<rid>" SDK pack, which ships the
    # nethost headers/library used to embed the runtime. Its directory name is
    # RID-specific (win-x64, osx-arm64, ubuntu.24.04-x64, ...) so it is located
    # by globbing rather than hardcoding a RID.
    get_filename_component(DOTNET_BIN_DIR "${DOTNET_EXECUTABLE}" DIRECTORY)
    file(GLOB NETHOST_NATIVE_DIRS
        "${DOTNET_BIN_DIR}/packs/Microsoft.NETCore.App.Host.*/*/runtimes/*/native"
        "$ENV{DOTNET_ROOT}/packs/Microsoft.NETCore.App.Host.*/*/runtimes/*/native"
        "$ENV{HOME}/.dotnet/packs/Microsoft.NETCore.App.Host.*/*/runtimes/*/native"
        "C:/Program Files/dotnet/packs/Microsoft.NETCore.App.Host.*/*/runtimes/*/native")
    list(LENGTH NETHOST_NATIVE_DIRS NETHOST_NATIVE_DIRS_COUNT)

    if (NETHOST_NATIVE_DIRS_COUNT EQUAL 0)
        message(WARNING "FRACTAL_CSHARP is ON but the Microsoft.NETCore.App.Host pack (nethost) was not "
            "found next to the 'dotnet' CLI. Install the .NET 8 SDK (not just the runtime) or configure "
            "with -DFRACTAL_CSHARP=OFF. Disabling C# scripting for this configure.")
        set(FRACTAL_CSHARP OFF)
    else()
        list(GET NETHOST_NATIVE_DIRS 0 NETHOST_NATIVE_DIR)
        find_library(NETHOST_LIBRARY NAMES libnethost.a nethost.lib nethost PATHS "${NETHOST_NATIVE_DIR}" NO_DEFAULT_PATH)
        if (NOT NETHOST_LIBRARY)
            message(WARNING "FRACTAL_CSHARP is ON but libnethost could not be found in ${NETHOST_NATIVE_DIR}. "
                "Disabling C# scripting for this configure.")
            set(FRACTAL_CSHARP OFF)
        endif()
    endif()
endif()

if (FRACTAL_CSHARP)
    message(STATUS "C# scripting: ENABLED (dotnet: ${DOTNET_EXECUTABLE}, nethost: ${NETHOST_LIBRARY})")
    add_compile_definitions(FRACTAL_CSHARP)
    include_directories(Engine/Thirdparty/includes/nethost)

    # ScriptCore and GameScripts are always built Release regardless of the
    # native CMAKE_BUILD_TYPE (there is no reason to debug-build them in lockstep
    # with the engine, and it sidesteps multi-config generator-expression noise).
    set(FR_SCRIPTS_OUTPUT_DIR "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/Scripts")

    add_custom_target(FractalScriptCore ALL
        COMMAND "${DOTNET_EXECUTABLE}" build "${CMAKE_SOURCE_DIR}/Game/ScriptCore/ScriptCore.csproj"
                -c Release -o "${FR_SCRIPTS_OUTPUT_DIR}/ScriptCore" --nologo
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/Game"
        COMMENT "Building FractalScriptCore.dll (C# engine API)"
        VERBATIM)

    add_custom_target(GameScripts ALL
        COMMAND "${DOTNET_EXECUTABLE}" build "${CMAKE_SOURCE_DIR}/Game/Scripts/GameScripts.csproj"
                -c Release -o "${FR_SCRIPTS_OUTPUT_DIR}/Game" --nologo
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/Game"
        COMMENT "Building GameScripts.dll (user C# game scripts)"
        VERBATIM)
    add_dependencies(GameScripts FractalScriptCore)
else()
    message(STATUS "C# scripting: DISABLED")
endif()

add_subdirectory(Engine)
add_subdirectory(Runtime)
add_subdirectory(Editor)