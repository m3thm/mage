# MAGE

![Build Status](https://github.com/m3thm/mage/actions/workflows/build.yml/badge.svg?branch=main)

A lightweight, cross-platform OpenGL renderer written in C++17. Mage is a personal, learning-driven project that began with [LearnOpenGL](https://learnopengl.com/) and is evolving into an independent rendering framework, with the aim of becoming the foundation of a game engine.

![Mage viewport](.github/images/mage-screenshot-0.3.0.png)

## Features

- **Lighting:** forward Phong shading with directional, point and spot lights, attenuation and a camera flashlight
- **Geometry and materials:** indexed and procedural meshes, diffuse and specular maps, linear and sRGB textures
- **Resources:** move-only RAII GPU objects and generational handles with stale-handle detection
- **Architecture:** static engine library (`mage_engine`) with a separate sandbox app, input, timing, fly camera and OpenGL debug output

Built with OpenGL 3.3 Core, GLFW, GLAD, GLM, stb_image and CMake. Dependencies are included in `external/`.

## Platform Support

Debug and Release builds are verified in CI on Windows (x86-64), macOS (Apple Silicon and Intel) and Ubuntu 24.04 (x86-64). macOS uses an OpenGL 4.1 Core context, and OpenGL is deprecated there. Passing builds do not guarantee runtime compatibility with every GPU or driver.

## Getting Started

### Precompiled builds

Download from [Releases](https://github.com/m3thm/mage/releases), extract the whole archive and keep the executable, shaders and assets together. Windows may need the [Visual C++ Redistributable](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist/).

### Building from source

You need Git, CMake 3.16+, a C++17 compiler and an OpenGL-capable GPU.

```sh
git clone https://github.com/m3thm/mage.git
cd mage
```

**Windows** (Visual Studio with Desktop development with C++ recommended):

```powershell
cmake -S . -B build
cmake --build build --config Release --parallel
.\build\sandbox\bin\Release\sandbox.exe
```

**macOS and Linux:** first install the dependencies.

```sh
# macOS
xcode-select --install
brew install cmake ninja

# Ubuntu 24.04
sudo apt-get update
sudo apt-get install -y build-essential cmake ninja-build pkg-config \
    libgl1-mesa-dev xorg-dev libwayland-dev libxkbcommon-dev \
    wayland-protocols extra-cmake-modules
```

Then build and run:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/sandbox/bin/Release/sandbox
```

## Controls

| Input | Action |
|---|---|
| W / A / S / D | Move |
| Mouse | Look around |
| Scroll wheel | Adjust field of view |
| L | Toggle flashlight |
| F1 / F2 | Solid / wireframe |
| Esc | Exit |

## Roadmap

The platform and resource foundations are complete. Mage is not yet production-ready.

- [ ] Renderer submission API and uniform buffers (next)
- [ ] Render queues, state caching and frustum culling
- [ ] Dear ImGui and diagnostics
- [ ] Framebuffers, HDR, tone mapping and MSAA
- [ ] Skyboxes, transparency and shadow mapping
- [ ] glTF loading and normal mapping
- [ ] PBR and image-based lighting

## License

Mage's original contributions are licensed under CC BY-NC 4.0. Third-party libraries, educational material and demo assets keep their own licenses. See [LICENSE.md](LICENSE.md), [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) and [licenses/](licenses/).