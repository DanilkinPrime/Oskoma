cmake_minimum_required(VERSION 3.16)
project(FractalRuntime LANGUAGES CXX)

file(GLOB_RECURSE RuntimeSources "${CMAKE_CURRENT_SOURCE_DIR}/Source/App.cpp")
add_executable(FractalRuntime ${RuntimeSources})

target_include_directories(FractalRuntime PRIVATE
    "${CMAKE_SOURCE_DIR}/Engine/Source"
    "${CMAKE_SOURCE_DIR}/Engine/Thirdparty/includes"
)
target_link_libraries(FractalRuntime PRIVATE FractalEngine)

if(FRACTAL_CSHARP)
    set_target_properties(FractalRuntime PROPERTIES ENABLE_EXPORTS ON)
endif()
