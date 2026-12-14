# MAGE

![Build Status](https://github.com/m3thm/mage/actions/workflows/build.yml/badge.svg?branch=main)

A lightweight, cross-platform OpenGL renderer written in modern C++.
Mage is a personal graphics programming project focused on building a real-time renderer from the ground up, exploring graphics programming concepts, and developing a clean, reusable rendering architecture that can eventually serve as the foundation of a game engine.
The project began as an implementation of the concepts covered in [LearnOpenGL](https://learnopengl.com/) and is gradually evolving into an independently structured rendering framework.

![Mage viewport](git-content/mage-screenshot.png)

## Features

### Rendering

- OpenGL 3.3 Core rendering baseline
- Multi-light forward rendering with world-space Phong lighting
- Directional, point, and spot lights
- Distance attenuation and smooth spotlight falloff
- Textured materials with diffuse and specular maps
- Camera-mounted flashlight
- Solid and wireframe rendering modes
- RAII-based shader, mesh, and texture abstractions
- Shader uniform location caching
- Dynamic viewport resizing and depth testing

### Engine Architecture

- Reusable static engine library (`mage_engine`)
- Separate sandbox application
- Callback-based application lifecycle
- Cross-platform window and context management
- Per-frame keyboard and mouse input system
- Frame-rate-independent movement and portable time management
- Independent camera and fly-camera controller
- Executable-relative asset loading
- OpenGL debug output with portable error-checking fallback
- Automatic runtime asset copying through CMake

## Tech Stack

- **C++17** - Core programming language
- **OpenGL 3.3 Core** - Graphics API
- **GLFW** - Window creation, context management, and input handling
- **GLAD** - OpenGL function loading
- **GLM** - math library for graphics programming
- **stb_image** - image loading
- **CMake** - Build system configuration
- **Visual Studio 2026** - Primary development environment

Third-party dependencies are included in `external/` and built through CMake.

## Platform Support

| Platform | Architecture | Build status |
|---|---|---|
| Windows | x86-64 | Debug and Release verified |
| macOS | ARM64 (Apple Silicon) | Debug and Release verified |
| macOS | x86-64 (Intel) | Debug and Release verified |
| Linux (Ubuntu 24.04) | x86-64 | Debug and Release verified |

All listed configurations are covered by the GitHub Actions build matrix.
Mage targets OpenGL 3.3 Core functionality. On macOS, an OpenGL 4.1 Core context is requested for compatibility with Apple's OpenGL implementation.
Automated build verification does not guarantee runtime compatibility on every GPU, driver, or operating system version. OpenGL is deprecated on macOS.

## Getting Started

### Precompiled Builds

Visit the [Releases](https://github.com/m3thm/mage/releases) page for available builds.

Extract the entire release archive and keep the executable, shaders, and assets together. No source checkout or development environment is required to run a compatible precompiled build.
A compatible GPU and graphics driver are required.
Windows builds may require the [Microsoft Visual C++ Redistributable](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist/).

### Building from Source

#### Requirements

- C++17-compatible compiler
- CMake 3.16 or newer
- Compatible OpenGL-capable GPU and graphics driver
- Git

Clone the repository:

```sh
git clone https://github.com/m3thm/mage.git
cd mage
```

#### Windows

Visual Studio with the Desktop development with C++ workload is recommended.

```sh
cmake -S . -B build
cmake --build build --config Release --parallel
```

Run:

```powershell
.\build\sandbox\bin\Release\sandbox.exe
```

Alternatively, open the repository directly in Visual Studio and select the `sandbox` executable target.

#### macOS

Install the Xcode command-line tools:

```sh
xcode-select --install
```

Install CMake and Ninja using Homebrew:

```sh
brew install cmake ninja
```

Configure and build:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

Run:

```sh
./build/sandbox/bin/Release/sandbox
```

#### Linux

For Ubuntu 24.04, install the required development packages:

```sh
sudo apt-get update
sudo apt-get install -y \
    build-essential \
    cmake \
    ninja-build \
    pkg-config \
    libgl1-mesa-dev \
    xorg-dev \
    libwayland-dev \
    libxkbcommon-dev \
    wayland-protocols \
    extra-cmake-modules
```

Configure and build:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

Run:

```sh
./build/sandbox/bin/Release/sandbox
```

## Controls

| Input | Action |
|---|---|
| W / A / S / D | Move forward / left / backward / right |
| Mouse | Look around |
| Scroll wheel | Adjust field of view |
| L | Toggle flashlight |
| F1 | Solid rendering |
| F2 | Wireframe rendering |
| Esc | Exit application |

## Project Structure

```text
mage/
├── engine/
│   ├── include/mage/
│   │   ├── core/       # Application and platform infrastructure
│   │   ├── gfx/        # OpenGL operations and GPU resources
│   │   └── render/     # Camera, materials, and lighting
│   └── src/
│       ├── core/
│       ├── gfx/
│       ├── render/
│       └── assets/
├── sandbox/            # Demonstration application
├── shaders/            # GLSL shader programs
├── assets/             # Runtime resources
├── external/           # Third-party dependencies
├── .github/workflows/  # Continuous integration
└── CMakeLists.txt
```

The engine is built as a static library, while the sandbox acts as a client application used to demonstrate and test rendering features.
The platform layer is responsible for application lifecycle, window management, input, timing, and resource paths. Graphics operations are encapsulated within the graphics layer, while higher-level rendering concepts are developed independently of platform-specific implementation details.

## Development Roadmap

- [x] Modern OpenGL fundamentals
- [x] Textured geometry and multiple-light Phong rendering
- [x] Engine and sandbox separation
- [x] Application and platform infrastructure
- [x] Portable resource loading
- [x] Cross-platform build automation
- [ ] Structured vertex data and indexed meshes
- [ ] GPU resource pools and generational handles
- [ ] Renderer submission API and uniform buffers
- [ ] Render queues, state caching, and frustum culling
- [ ] Dear ImGui integration and renderer diagnostics
- [ ] Framebuffers, HDR, tone mapping, and MSAA
- [ ] Skyboxes and transparency
- [ ] Shadow mapping
- [ ] glTF model loading and normal mapping
- [ ] Physically based rendering (PBR)
- [ ] Image-based lighting (IBL)

## Project Status

Mage is under active development. The foundational platform layer is complete, and the project is transitioning from direct forward rendering towards a more reusable renderer architecture with explicit resource ownership, render submission, and fixed rendering passes.
This remains a learning-driven project rather than a production-ready game engine.

## References

- [LearnOpenGL](https://learnopengl.com/)
- [OpenGL Wiki](https://www.khronos.org/opengl/wiki/)
- [GLFW](https://www.glfw.org/)
- [GLAD](https://github.com/Dav1dde/glad)
- [GLM](https://github.com/g-truc/glm)
- [stb](https://github.com/nothings/stb)