cmake_minimum_required(VERSION 3.16)
project(FractalEngine LANGUAGES C CXX)

file(GLOB_RECURSE EngineSources
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.hpp"
)

add_library(FractalEngine STATIC ${EngineSources})

target_include_directories(FractalEngine
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/Source"
        "${CMAKE_CURRENT_SOURCE_DIR}/Thirdparty/includes"
)

target_link_libraries(FractalEngine
    PUBLIC
        OpenGL::GL
        glfw
        glad
        glm
        assimp
        tinyxml2
)

if(FRACTAL_CSHARP)
    add_dependencies(FractalEngine FractalScriptCore GameScripts)

    # .NET hosting headers: nethost.h, hostfxr.h, coreclr_delegates.h
    target_include_directories(FractalEngine PRIVATE
        "${NETHOST_NATIVE_DIR}"
    )

    target_link_libraries(FractalEngine PUBLIC
        "${NETHOST_LIBRARY}"
    )

    if(UNIX AND NOT APPLE)
        target_link_libraries(FractalEngine PUBLIC ${CMAKE_DL_LIBS})
    endif()
endif()
