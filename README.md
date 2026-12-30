# MAGE

![Build Status](https://github.com/m3thm/mage/actions/workflows/build.yml/badge.svg?branch=main)

Mage is a cross-platform OpenGL renderer written in C++17. The goal is to eventually flesh out a full game engine in the future.

![Mage viewport](.github/images/mage-screenshot.png)

## Features

- Forward renderer with fixed passes, sorted draw queues and frustum culling
- Linear HDR with Reinhard or filmic (ACES approx.) tone mapping, sRGB output, MSAA and RGB gain/contrast/saturation grading
- Configurable, hardware-aware anisotropic filtering
- Exponential distance and height fog for lit and unlit materials
- Metallic-roughness PBR with GGX, directional/point/spot lights and texel-snapped directional shadows
- HDR IBL with diffuse irradiance, GGX reflections, BRDF LUT and independent diffuse/specular strengths
- Fixed-direction convolution for smooth diffuse and rough specular environment lighting
- Static and GPU-skinned glTF 2.0 with parent-first node hierarchies, normal maps and cutout shadows
- Skyboxes and alpha-blended transparency
- Renderer-owned ResourceManager with typed generational handles
- Dear ImGui diagnostics, debug drawing and runtime material editing
- Single-image output to window or display-ready RGBA8 texture

## Getting Started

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

## Sandbox
 
Press **F3** to pick a scene:
 
- **Material Lab:** spheres with varying roughness and metallic values
- **Model Showcase:** textured models with cutouts, glass and normal mapping
- **Skinning Lab:** posable GPU-skinned characters
 
The same panel adjusts lighting, shadows, tone mapping, color grading, fog and materials in real time.
 
## Tests
 
Build with `BUILD_TESTING=ON`, then run:
 
```sh
ctest --test-dir build -C Release --output-on-failure
```
 
Add `-DMAGE_GL_TESTS=ON` when configuring to include the lighting integration test (requires a desktop OpenGL context).
## Limitations

- GPU linear blend skinning supports one four-influence set and up to 128 joints per skin. PBR supports skinned draws. The built-in unlit shader is static only.
- The caller supplies a local matrix per node or uses the rest pose. No clip sampling, playback, animation blending, morph targets or GPU instancing.
- One viewport at a time. No picking or shadow cascades.
- One directional shadow map follows the camera. Receivers outside its coverage are lit.
- Transparent objects are sorted per object and do not cast shadows.
- At most eight lights per frame.
- One diffuse and one specular environment per view, with no local light or reflection probes.
- Fog affects scene geometry. The skybox and debug overlays remain unfogged.

## License

Mage's original contributions are [MIT licensed](LICENSE.md). Third-party libraries and assets keep their own licenses, listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Earlier tagged releases retain the license and notices that shipped with them.
