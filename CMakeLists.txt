cmake_minimum_required(VERSION 3.16)

project(mage LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Disable unnecessary GLFW components
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

# GLFW
add_subdirectory(external/glfw)

# GLAD
add_library(glad STATIC
    external/glad/src/glad.c
)

target_include_directories(glad PUBLIC
    external/glad/include
)

# OpenGL
find_package(OpenGL REQUIRED)

# Our renderer
add_executable(Renderer
    src/main.cpp
)

# Link dependencies
target_link_libraries(Renderer PRIVATE
    glfw
    glad
    OpenGL::GL
)