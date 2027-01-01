cmake_minimum_required(VERSION 3.20)
project(Oskoma VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Windows: link the C++ runtime statically, so players need no redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(USE_MSVC_RUNTIME_LIBRARY_DLL OFF CACHE BOOL "" FORCE)

include(FetchContent)

set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
# Linux: build for X11 (also runs on Wayland through XWayland).
set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "")

FetchContent_Declare(glfw GIT_REPOSITORY https://github.com/glfw/glfw.git GIT_TAG 3.4 GIT_SHALLOW TRUE)
FetchContent_Declare(glm  GIT_REPOSITORY https://github.com/g-truc/glm.git GIT_TAG 1.0.1 GIT_SHALLOW TRUE)
FetchContent_Declare(stb  GIT_REPOSITORY https://github.com/nothings/stb.git GIT_TAG 21866938dc8288aec83f31bb02e655a0d3847cd7)
FetchContent_MakeAvailable(glfw glm stb)

# Audio: single header, so only download it (SOURCE_SUBDIR skips its own build).
FetchContent_Declare(miniaudio GIT_REPOSITORY https://github.com/mackron/miniaudio.git
    GIT_TAG 0.11.25 GIT_SHALLOW TRUE SOURCE_SUBDIR do-not-build)
FetchContent_MakeAvailable(miniaudio)

# Physics. AVX and friends stay off so the downloadable builds run on older CPUs.
foreach(option USE_AVX USE_AVX2 USE_AVX512 USE_LZCNT USE_TZCNT USE_F16C USE_FMADD
        INTERPROCEDURAL_OPTIMIZATION OVERRIDE_CXX_FLAGS ENABLE_ALL_WARNINGS
        ENABLE_OBJECT_STREAM DEBUG_RENDERER_IN_DEBUG_AND_RELEASE PROFILER_IN_DEBUG_AND_RELEASE)
    set(${option} OFF CACHE BOOL "" FORCE)
endforeach()
set(CPP_RTTI_ENABLED ON CACHE BOOL "" FORCE)
set(USE_STATIC_MSVC_RUNTIME_LIBRARY ON CACHE BOOL "" FORCE)
FetchContent_Declare(jolt GIT_REPOSITORY https://github.com/jrouwe/JoltPhysics.git
    GIT_TAG v5.5.0 GIT_SHALLOW TRUE SOURCE_SUBDIR Build)
FetchContent_MakeAvailable(jolt)

find_package(OpenGL REQUIRED)

# Editor UI, model loading and JSON. All header-only or a few sources.
FetchContent_Declare(imgui GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.93.1-docking GIT_SHALLOW TRUE SOURCE_SUBDIR do-not-build)
FetchContent_Declare(imguizmo GIT_REPOSITORY https://github.com/CedricGuillemet/ImGuizmo.git
    GIT_TAG 5b473bc30438dc128520b90b688745bca85c4a91 SOURCE_SUBDIR do-not-build)
FetchContent_Declare(json GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.12.0 GIT_SHALLOW TRUE SOURCE_SUBDIR do-not-build)
FetchContent_Declare(tinygltf GIT_REPOSITORY https://github.com/syoyo/tinygltf.git
    GIT_TAG v2.9.7 GIT_SHALLOW TRUE SOURCE_SUBDIR do-not-build)
FetchContent_Declare(tinyobj GIT_REPOSITORY https://github.com/tinyobjloader/tinyobjloader.git
    GIT_TAG v2.0.0-rc4 GIT_SHALLOW TRUE SOURCE_SUBDIR do-not-build)
FetchContent_MakeAvailable(imgui imguizmo json tinygltf tinyobj)

# ---- .NET hosting ------------------------------------------------------------
find_program(DOTNET_EXECUTABLE dotnet REQUIRED)
if(NOT DOTNET_ROOT)
    get_filename_component(dotnet_real "${DOTNET_EXECUTABLE}" REALPATH)
    get_filename_component(DOTNET_ROOT "${dotnet_real}" DIRECTORY)
endif()
if(CMAKE_SYSTEM_PROCESSOR MATCHES "arm64|aarch64|ARM64")
    set(dotnet_arch arm64)
else()
    set(dotnet_arch x64)
endif()
file(GLOB nethost_headers
    "${DOTNET_ROOT}/packs/Microsoft.NETCore.App.Host.*-${dotnet_arch}/10.*/runtimes/*/native/nethost.h")
if(NOT nethost_headers)
    message(FATAL_ERROR "nethost.h not found under ${DOTNET_ROOT}. Install the .NET 10 SDK or pass -DDOTNET_ROOT=...")
endif()
list(SORT nethost_headers COMPARE NATURAL ORDER DESCENDING)
list(GET nethost_headers 0 nethost_header)
get_filename_component(NETHOST_DIR "${nethost_header}" DIRECTORY)

add_library(glad STATIC external/glad/src/gl.c)
target_include_directories(glad PUBLIC external/glad/include)

add_library(oskoma STATIC
    engine/src/Application.cpp
    engine/src/Audio.cpp
    engine/src/PhysicsWorld.cpp
    engine/src/PostProcess.cpp
    engine/src/Scene.cpp
    engine/src/ScriptEngine.cpp
    engine/src/Assets.cpp
    engine/src/Camera.cpp
    engine/src/Framebuffer.cpp
    engine/src/GameConfig.cpp
    engine/src/MeshRenderer.cpp
    engine/src/ModelLoader.cpp
    engine/src/SceneSerializer.cpp
    engine/src/SkyRenderer.cpp
    engine/src/Input.cpp
    engine/src/Mesh.cpp
    engine/src/Shader.cpp
    engine/src/SpriteRenderer.cpp
    engine/src/Texture.cpp
)
target_include_directories(oskoma PUBLIC engine/include PRIVATE
    ${stb_SOURCE_DIR} ${miniaudio_SOURCE_DIR}
    ${json_SOURCE_DIR}/single_include ${tinygltf_SOURCE_DIR} ${tinyobj_SOURCE_DIR})
target_link_libraries(oskoma PUBLIC glfw glm::glm PRIVATE glad OpenGL::GL Jolt ${CMAKE_DL_LIBS})
find_package(Threads REQUIRED)
target_link_libraries(oskoma PRIVATE Threads::Threads)
target_include_directories(oskoma PRIVATE "${NETHOST_DIR}")
if(WIN32)
    target_link_libraries(oskoma PRIVATE "${NETHOST_DIR}/nethost.lib")
else()
    target_link_libraries(oskoma PRIVATE "${NETHOST_DIR}/libnethost.a")
    target_compile_definitions(oskoma PRIVATE NETHOST_USE_AS_STATIC)
endif()
if(WIN32)
    # windows.h must not turn std::min and std::max into macros.
    target_compile_definitions(oskoma PRIVATE NOMINMAX)
endif()
if(UNIX AND NOT APPLE)
    target_link_libraries(oskoma PRIVATE m)
endif()

add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp
    ${imguizmo_SOURCE_DIR}/src/ImGuizmo.cpp)
target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends
    ${imgui_SOURCE_DIR}/misc/cpp ${imguizmo_SOURCE_DIR}/src)
target_link_libraries(imgui PUBLIC glfw ${CMAKE_DL_LIBS})

add_library(runtime STATIC sandbox/Runtime.cpp)
target_include_directories(runtime PUBLIC sandbox)
target_link_libraries(runtime PUBLIC oskoma imgui)

add_executable(sandbox sandbox/main.cpp sandbox/Editor.cpp)      # the editor
target_link_libraries(sandbox PRIVATE runtime)
target_include_directories(sandbox PRIVATE ${json_SOURCE_DIR}/single_include)

# The exported game. Its file name comes from the title in assets/game.json.
set(game_json "${CMAKE_CURRENT_SOURCE_DIR}/sandbox/assets/game.json")
set(game_name "")
if(EXISTS "${game_json}")
    file(READ "${game_json}" game_text)
    string(JSON game_name ERROR_VARIABLE game_error GET "${game_text}" title)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${game_json}")
endif()
string(REGEX REPLACE "[^A-Za-z0-9_-]" "" game_name "${game_name}")
string(TOLOWER "${game_name}" game_lower)
if(game_lower MATCHES "^(|sandbox|scripts|assets|dotnet|notfound)$" OR game_lower MATCHES "notfound$")
    set(game_name "Game")
endif()
add_executable(player sandbox/Player.cpp)
target_link_libraries(player PRIVATE runtime)
set_target_properties(player PROPERTIES OUTPUT_NAME "${game_name}")
if(MSVC)
    # No console window behind the game.
    set_target_properties(player PROPERTIES WIN32_EXECUTABLE TRUE)
    target_link_options(player PRIVATE /ENTRY:mainCRTStartup)
endif()
target_compile_definitions(sandbox PRIVATE
    OSKOMA_ASSET_SOURCE="${CMAKE_CURRENT_SOURCE_DIR}/sandbox/assets"
    OSKOMA_SCRIPT_PROJECT="${CMAKE_CURRENT_SOURCE_DIR}/sandbox/scripts/Game.csproj")
target_link_libraries(sandbox PRIVATE oskoma)
add_custom_command(TARGET sandbox POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/sandbox/assets" "$<TARGET_FILE_DIR:sandbox>/assets")

# ---- C# assemblies ------------------------------------------------------------
set(scripts_out "$<TARGET_FILE_DIR:sandbox>/scripts")
add_custom_target(scripts ALL
    COMMAND ${DOTNET_EXECUTABLE} build
        "${CMAKE_CURRENT_SOURCE_DIR}/managed/Oskoma.ScriptCore/Oskoma.ScriptCore.csproj"
        -c Release -o "${scripts_out}" --nologo
    COMMAND ${DOTNET_EXECUTABLE} build
        "${CMAKE_CURRENT_SOURCE_DIR}/sandbox/scripts/Game.csproj"
        -c Release -o "${scripts_out}" "-p:ScriptCoreDir=${scripts_out}" --nologo
    COMMENT "Building C# assemblies"
    VERBATIM)
if(WIN32)
    add_custom_command(TARGET sandbox POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${NETHOST_DIR}/nethost.dll" "$<TARGET_FILE_DIR:sandbox>")
endif()

# Two downloads: "game" (what players get) and "editor" (the engine you work in).
install(TARGETS player RUNTIME DESTINATION . COMPONENT game)
install(PROGRAMS "$<TARGET_FILE:sandbox>" DESTINATION . COMPONENT editor
        RENAME "OskomaEditor${CMAKE_EXECUTABLE_SUFFIX}")

# A private copy of the .NET runtime, so nothing has to be installed to run them.
option(OSKOMA_BUNDLE_DOTNET "Ship the .NET runtime with the game and editor" ON)
set(dotnet_folders "")
if(OSKOMA_BUNDLE_DOTNET)
    foreach(part host/fxr shared/Microsoft.NETCore.App)
        file(GLOB versions RELATIVE "${DOTNET_ROOT}/${part}" "${DOTNET_ROOT}/${part}/10.*")
        if(NOT versions)
            message(FATAL_ERROR "No .NET 10 runtime in ${DOTNET_ROOT}/${part}")
        endif()
        list(SORT versions COMPARE NATURAL)
        list(GET versions -1 latest)
        list(APPEND dotnet_folders "${part}/${latest}")
    endforeach()
endif()

foreach(component game editor)
    # The editor keeps the .pdb files, so script errors show line numbers.
    set(skip_symbols "")
    if(component STREQUAL "game")
        set(skip_symbols PATTERN "*.pdb" EXCLUDE)
    endif()
    install(DIRECTORY "$<TARGET_FILE_DIR:sandbox>/scripts" DESTINATION . COMPONENT ${component}
            ${skip_symbols} PATTERN "build.log" EXCLUDE)
    install(DIRECTORY sandbox/assets DESTINATION . COMPONENT ${component} PATTERN "*.tmp" EXCLUDE)
    if(WIN32)
        install(FILES "${NETHOST_DIR}/nethost.dll" DESTINATION . COMPONENT ${component})
    endif()
    foreach(folder IN LISTS dotnet_folders)
        get_filename_component(parent "${folder}" DIRECTORY)
        install(DIRECTORY "${DOTNET_ROOT}/${folder}" DESTINATION "dotnet/${parent}"
                USE_SOURCE_PERMISSIONS COMPONENT ${component})
    endforeach()
    if(OSKOMA_BUNDLE_DOTNET)
        foreach(notice LICENSE.txt ThirdPartyNotices.txt)
            if(EXISTS "${DOTNET_ROOT}/${notice}")
                install(FILES "${DOTNET_ROOT}/${notice}" DESTINATION dotnet COMPONENT ${component})
            endif()
        endforeach()
    endif()
endforeach()
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT sandbox)
