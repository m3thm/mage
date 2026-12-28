# MAGE

![Build Status](https://github.com/m3thm/mage/actions/workflows/build.yml/badge.svg?branch=main)

A cross-platform OpenGL renderer written in C++17. Mage began as a [LearnOpenGL](https://learnopengl.com/) learning project and is growing into an independent rendering library, with the aim of becoming the foundation of a game engine.

![Mage viewport](.github/images/mage-screenshot-0.11.0.png)

## Features

- Forward renderer with fixed render passes, sorted draw queues and frustum culling
- Linear HDR pipeline with tone mapping, sRGB output and MSAA
- Metallic-roughness PBR with GGX direct lighting and directional shadows
- Directional, point and spot lights
- Image-based lighting with diffuse irradiance, GGX reflections and a BRDF lookup table
- Static glTF 2.0 models with normal maps, alpha cutouts and parent-first node hierarchies
- Skyboxes and alpha-blended transparency
- A ResourceManager with typed generational handles, owned by Renderer
- Dear ImGui diagnostics and debug drawing

## Getting Started

Prebuilt binaries are on the [Releases](https://github.com/m3thm/mage/releases) page.

To build from source you need Git, CMake 3.16+, a C++17 compiler and OpenGL 3.3 support.

On Ubuntu, install the dependencies first:

```sh
sudo apt-get install build-essential cmake pkg-config libgl1-mesa-dev xorg-dev \
    libwayland-dev libxkbcommon-dev wayland-protocols extra-cmake-modules
```

Then, on any platform:

```sh
git clone https://github.com/m3thm/mage.git
cd mage
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

The executable is in `build/sandbox/bin/Release/`. CI builds Windows, Ubuntu 24.04 and macOS (Intel and Apple Silicon).

## Controls

WASD to move, mouse to look, scroll to zoom, **F3** for the diagnostics panel, **L** for the flashlight, **F1/F2** for solid or wireframe, **Esc** to exit.

## Sandbox scenes

Press **F3** and choose **Scene**. Switching resets the camera. Both scenes load at startup.

**Material lab** shows 25 spheres with a shared mesh, with roughness increasing left to right and metallic increasing top to bottom.

**Model scene** places a sci-fi helmet and a vase of flowers on a tiled floor. Look for cutout leaf shadows, blended glass and repeating normal maps. Keep the assets/models folder beside the executable.

Use Diagnostics to adjust lighting, sky preview and exposure (disable both direct lights to isolate environment lighting), or **L** to toggle the flashlight in camera mode.

To use your own sky, add a 2:1 Radiance HDR panorama at `assets/environments/workshop.hdr` and rebuild; otherwise, a fresh build uses a procedural one.

## Limitations

- No skeletal animation or morph targets.
- Metallic and roughness are approximated with Phong shading.
- One directional light casts shadows, within a fixed area around the world origin.
- Transparent objects are sorted per object and do not cast shadows.
- At most eight lights per frame.

## License

Mage's original contributions are [MIT licensed](LICENSE.md). Third-party libraries and assets keep their own licenses, listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Earlier tagged releases retain the license and notices that shipped with them.