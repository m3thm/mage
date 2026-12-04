# MAGE

A lightweight OpenGL renderer written in modern C++.
mage is a personal graphics programming project of mine focused on building
a renderer from the ground up and understanding how real-time
rendering works.

The project follows [LearnOpenGL](https://learnopengl.com/) as a
learning resource and will gradually evolve into a more structured
renderer.

## Tech Stack

- **C++17** - Core programming language
- **OpenGL 3.3 Core** - Graphics API
- **GLFW** - Window creation, context management, and input handling
- **GLAD** - OpenGL function loading
- **GLM** - math library for graphics programming
- **stb_image** - image loading
- **CMake** - Build system configuration
- **Visual Studio 2026** - Primary development environment

Third-party dependencies are included in `external/`
and built through CMake.

## Getting Started

### Requirements

- A C++17-compatible compiler
- CMake 3.16 or newer
- A GPU and graphics driver supporting OpenGL 3.3 or higher

On Windows, Visual Studio 2026 with the
Desktop development with C++ workload is recommended.

### Build

From the repository root:

```sh
cmake -S . -B build
cmake --build build --config Debug
```

Alternatively, open the repository folder directly in
Visual Studio using File > Open > Folder.
Select the mage executable target and build/run the project.

## Project Status
 
mage renders a lit, textured scene that you can fly through with a free camera.
Development is currently working through the Lighting section of LearnOpenGL.
 
### Implemented
 
- Window, input handling, and dynamic viewport resizing
- RAII abstractions for shaders, textures, and meshes
- Perspective projection, depth testing, and a fly camera with mouse-look and zoom
- Phong lighting (ambient, diffuse, specular) with a movable, animated light source
- `Material` and `Light` types that upload to matching GLSL structs
- Diffuse and specular lighting maps
 
### Upcoming
 
- Light casters (directional, point, spotlight) and multiple lights
- Model loading
- Advanced rendering techniques

## Controls

| Input | Action |
|-------|--------|
| WASD | Move forward, left, backward, and right |
| Mouse | Look around |
| Scroll wheel | Adjust field of view |
| F1 / F2 | Solid / wireframe rendering |
| ESC | Exit application |

## References

- [LearnOpenGL](https://learnopengl.com/)
- [OpenGL Wiki](https://www.khronos.org/opengl/wiki/)
- [GLFW](https://www.glfw.org/), [GLAD](https://github.com/Dav1dde/glad), [GLM](https://github.com/g-truc/glm)