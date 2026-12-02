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

The core fundamentals of real-time 3D rendering have been implemented, following the Getting Started section of LearnOpenGL.

mage currently supports interactive navigation through a textured 3D scene using a reusable fly camera. The next development phase will focus on refining the renderer's architecture and introducing lighting and materials.

### Implemented Features

- OpenGL context, window management, and input handling
- Vertex and indexed rendering with solid and wireframe modes
- RAII-based shader abstraction and uniform management
- RAII-based texture abstraction with image loading, filtering, mipmaps, and multi-texture sampling
- Matrix transformations, perspective projection, and depth testing
- Multiple textured objects in 3D space
- Reusable fly camera with frame-rate-independent movement, mouse-look, and zoom
- Dynamic viewport resizing and aspect ratio correction

### Upcoming Features

- Renderer architecture refinement and resource abstractions
- Lighting, materials, and lighting maps
- Multiple light sources
- Model loading
- Advanced rendering techniques

### Controls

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
- [GLFW](https://www.glfw.org/)
- [GLAD](https://github.com/Dav1dde/glad)
- [GLM](https://github.com/g-truc/glm)