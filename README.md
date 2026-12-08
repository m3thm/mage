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
 
The Getting Started and Lighting sections of LearnOpenGL are complete. MAGE currently renders a scene of textured cubes 
illuminated by a directional light, four coloured point lights, and a toggleable camera-mounted spotlight.

![a screenshot of mage's current viewport](git-content/mage-screenshot.png)
 
### Implemented
 
- OpenGL 3.3 Core context, window management, depth testing, and dynamic viewport resizing
- Free-fly camera with mouse-look, field-of-view adjustment, and frame-rate-independent movement
- RAII-based shader, texture, and mesh abstractions with non-copyable GPU resource ownership
- Shader uniform location caching and debug warnings for missing or inactive uniforms
- World-space Phong lighting with ambient, diffuse, and specular components
- Materials with diffuse and specular texture maps and configurable shininess
- Directional, point, and spot lights with distance attenuation and smooth spotlight falloff where applicable
- Multiple-light forward rendering with a configurable active light count (up to eight lights in the current shader)
- Camera-mounted flashlight and coloured point-light markers
- Reusable primitive geometry and shared meshes drawn with independent model and normal matrices
- Debug assertions for material and light parameters
 
### Upcoming

- Model loading
- Advanced rendering techniques

## Controls

| Input | Action |
|-------|--------|
| W / A / S / D | Move forward / left / backward / right |
| Mouse | Look around |
| Scroll wheel | Adjust field of view |
| L | Toggle flashlight |
| F1 | Solid rendering |
| F2 | Wireframe rendering |
| Esc | Exit application |

## References

- [LearnOpenGL](https://learnopengl.com/)
- [OpenGL Wiki](https://www.khronos.org/opengl/wiki/)
- [GLFW](https://www.glfw.org/), [GLAD](https://github.com/Dav1dde/glad), [GLM](https://github.com/g-truc/glm)
- [stb](https://github.com/nothings/stb)