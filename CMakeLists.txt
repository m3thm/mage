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
add_executable(mage
    src/Main.cpp
    src/Shader.cpp
    src/Shader.h
    src/stb_image.cpp
    src/Camera.h
    src/Camera.cpp
    src/Texture.h
    src/Texture.cpp 
    src/Mesh.h
    src/Mesh.cpp 
    src/Light.h 
    src/Material.h 
    src/Geometry.h 
)

target_include_directories(mage PRIVATE
    external/stb
    external/glm
)

# Link dependencies
target_link_libraries(mage PRIVATE
    glfw
    glad
    OpenGL::GL
)

target_compile_definitions(mage PRIVATE
    MAGE_SHADER_DIR="${CMAKE_CURRENT_SOURCE_DIR}/shaders"
    MAGE_TEXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets/textures"
)