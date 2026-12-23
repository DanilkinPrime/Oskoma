cmake_minimum_required(VERSION 3.16 FATAL_ERROR)
project(Fractal LANGUAGES C CXX)
set(CMAKE_CONFIGURATION_TYPES "Release" CACHE STRING "" FORCE)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin")

if(MSVC)
    add_compile_options(/W4 /arch:AVX2 /fp:fast /MP /DNOMINMAX)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    add_compile_options(-Wall -Wextra -Wpedantic -mavx2 -mfma -ffast-math)
endif()

find_package(OpenGL REQUIRED)
include(FetchContent)

# GLAD and GLM are already included in this repository.
add_subdirectory(Engine/Thirdparty/cmake/glad)
add_subdirectory(Engine/Thirdparty/includes/glm)

# The source trees for GLFW, Assimp and TinyXML2 are not present in the ZIP
# or registered as Git submodules. Fetch pinned versions during configuration.
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)

set(ASSIMP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ASSIMP_TOOLS OFF CACHE BOOL "" FORCE)
set(ASSIMP_INSTALL OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ZLIB ON CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

set(tinyxml2_BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.3.2
    GIT_SHALLOW TRUE
)
FetchContent_Declare(
    assimp
    GIT_REPOSITORY https://github.com/assimp/assimp.git
    GIT_TAG v5.0.1
    GIT_SHALLOW TRUE
)
FetchContent_Declare(
    tinyxml2
    GIT_REPOSITORY https://github.com/leethomason/tinyxml2.git
    GIT_TAG 10.0.0
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(glfw assimp tinyxml2)

# ---------------------------------------------------------------------------
# C# scripting (embedded CoreCLR via hostfxr)
# ---------------------------------------------------------------------------
option(FRACTAL_CSHARP "Embed .NET and build ScriptCore + GameScripts" ON)

if(FRACTAL_CSHARP)
    find_program(DOTNET_EXECUTABLE dotnet)
    if(NOT DOTNET_EXECUTABLE)
        message(WARNING "dotnet was not found; disabling C# scripting. Install the .NET 8 SDK or use -DFRACTAL_CSHARP=OFF.")
        set(FRACTAL_CSHARP OFF)
    endif()
endif()

if(FRACTAL_CSHARP)
    get_filename_component(DOTNET_ROOT_DIR "${DOTNET_EXECUTABLE}" DIRECTORY)

    # This workflow builds x64 on both Windows and Ubuntu.
    if(WIN32)
        set(DOTNET_RID "win-x64")
    elseif(APPLE)
        set(DOTNET_RID "osx-x64")
    else()
        set(DOTNET_RID "linux-x64")
    endif()

    file(GLOB NETHOST_NATIVE_DIRS
        "${DOTNET_ROOT_DIR}/packs/Microsoft.NETCore.App.Host.*/*/runtimes/${DOTNET_RID}/native"
        "$ENV{DOTNET_ROOT}/packs/Microsoft.NETCore.App.Host.*/*/runtimes/${DOTNET_RID}/native"
        "$ENV{HOME}/.dotnet/packs/Microsoft.NETCore.App.Host.*/*/runtimes/${DOTNET_RID}/native"
    )
    list(REMOVE_DUPLICATES NETHOST_NATIVE_DIRS)
    list(SORT NETHOST_NATIVE_DIRS COMPARE NATURAL ORDER DESCENDING)

    if(NOT NETHOST_NATIVE_DIRS)
        message(WARNING "The .NET host pack for ${DOTNET_RID} was not found; disabling C# scripting.")
        set(FRACTAL_CSHARP OFF)
    else()
        list(GET NETHOST_NATIVE_DIRS 0 NETHOST_NATIVE_DIR)
        find_library(NETHOST_LIBRARY
            NAMES nethost
            PATHS "${NETHOST_NATIVE_DIR}"
            NO_DEFAULT_PATH
        )
        if(NOT NETHOST_LIBRARY)
            message(WARNING "nethost library was not found in ${NETHOST_NATIVE_DIR}; disabling C# scripting.")
            set(FRACTAL_CSHARP OFF)
        endif()
    endif()
endif()

if(FRACTAL_CSHARP)
    message(STATUS "C# scripting: ENABLED (${DOTNET_EXECUTABLE}; ${NETHOST_LIBRARY})")
    add_compile_definitions(FRACTAL_CSHARP)

    set(FR_SCRIPTS_OUTPUT_DIR "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/Scripts")

    add_custom_target(FractalScriptCore ALL
        COMMAND "${DOTNET_EXECUTABLE}" build "${CMAKE_SOURCE_DIR}/Game/ScriptCore/ScriptCore.csproj"
                -c Release -o "${FR_SCRIPTS_OUTPUT_DIR}/ScriptCore" --nologo
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/Game"
        COMMENT "Building FractalScriptCore.dll"
        VERBATIM
    )

    add_custom_target(GameScripts ALL
        COMMAND "${DOTNET_EXECUTABLE}" build "${CMAKE_SOURCE_DIR}/Game/Scripts/GameScripts.csproj"
                -c Release -o "${FR_SCRIPTS_OUTPUT_DIR}/Game" --nologo
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/Game"
        COMMENT "Building GameScripts.dll"
        VERBATIM
    )
    add_dependencies(GameScripts FractalScriptCore)
else()
    message(STATUS "C# scripting: DISABLED")
endif()

add_subdirectory(Engine)
add_subdirectory(Runtime)
add_subdirectory(Editor)
