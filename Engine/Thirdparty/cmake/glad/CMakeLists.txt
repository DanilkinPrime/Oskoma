cmake_minimum_required(VERSION 3.16)
project(GLAD LANGUAGES C)

# Use the generated GLAD source already committed to the repository.
# This avoids requiring the legacy Python glad generator during CI builds.
add_library(glad STATIC
    "${CMAKE_CURRENT_LIST_DIR}/src/glad.c"
)

target_include_directories(glad PUBLIC
    "${CMAKE_CURRENT_LIST_DIR}/../../includes"
)
