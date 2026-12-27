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

find_package(OpenGL REQUIRED)

add_library(glad STATIC external/glad/src/gl.c)
target_include_directories(glad PUBLIC external/glad/include)

add_library(oskoma STATIC
    engine/src/Application.cpp
    engine/src/Camera.cpp
    engine/src/Input.cpp
    engine/src/Mesh.cpp
    engine/src/Shader.cpp
    engine/src/SpriteRenderer.cpp
    engine/src/Texture.cpp
)
target_include_directories(oskoma PUBLIC engine/include PRIVATE ${stb_SOURCE_DIR})
target_link_libraries(oskoma PUBLIC glfw glm::glm PRIVATE glad OpenGL::GL)

add_executable(sandbox sandbox/main.cpp)
target_link_libraries(sandbox PRIVATE oskoma)
add_custom_command(TARGET sandbox POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/sandbox/assets" "$<TARGET_FILE_DIR:sandbox>/assets")

install(TARGETS sandbox RUNTIME DESTINATION . COMPONENT game)
install(DIRECTORY sandbox/assets DESTINATION . COMPONENT game)
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT sandbox)
