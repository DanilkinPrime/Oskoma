cmake_minimum_required(VERSION 3.16)
project(FractalEditor LANGUAGES CXX)

file(GLOB_RECURSE EditorSources
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.h"
)
add_executable(FractalEditor ${EditorSources})

target_include_directories(FractalEditor PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/Source"
    "${CMAKE_SOURCE_DIR}/Engine/Source"
    "${CMAKE_SOURCE_DIR}/Engine/Thirdparty/includes"
)
target_link_libraries(FractalEditor PRIVATE FractalEngine)

if(FRACTAL_CSHARP)
    set_target_properties(FractalEditor PROPERTIES ENABLE_EXPORTS ON)
endif()
