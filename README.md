# MAGE

![Build Status](https://github.com/m3thm/mage/actions/workflows/build.yml/badge.svg?branch=main)

Mage is a cross-platform OpenGL renderer written in C++17. The goal is to eventually flesh out a full game engine in the future.

![Mage viewport](.github/images/mage-screenshot-0.14.0.png)

## Features

- Forward renderer with fixed render passes, sorted draw queues and frustum culling
- Linear HDR pipeline with tone mapping, sRGB output and MSAA
- Metallic-roughness PBR with GGX direct lighting and texel-snapped directional shadows
- Directional, point and spot lights
- Image-based lighting with diffuse irradiance, GGX reflections and a BRDF lookup table
- Static and GPU-skinned glTF 2.0 models, parent-first node hierarchies, normal maps and cutout shadows
- Skyboxes and alpha-blended transparency
- A ResourceManager with typed generational handles, owned by Renderer
- Dear ImGui diagnostics and debug drawing, Runtime material editing
- Single-image output to the window or a display-ready RGBA8 texture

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

## Sandbox scenes

Press F3 and pick a Scene (all load at startup; switching resets the camera):

- Material Lab: 25 spheres sharing a mesh—roughness increases left-to-right, metallic top-to-bottom.
- Model Showcase: Sci-fi helmet and vase on a tiled floor demonstrating leaf cutouts, blended glass, and normal mapping.
- Skinning Lab: Two characters sharing materials. The left uses the rest pose; rotate the right's head, torso, arms, or elbow, toggle Posed bounds for culling boxes, or click Reset pose.

Use Diagnostics to tweak lighting, sky preview, and exposure (disable direct lights to isolate IBL), or press L for the flashlight in camera mode.

### Editor controls

- Viewport window: Resizable scene panel under F3; collapse it to pause drawing.
- Material editor: Modifies materials per model/sphere until exit (changes are shared across instances).
- Shadows: Off by default in Material Lab, on in Model Showcase. Adjust Shadow box width to trade coverage for detail, or use Far shadow test to shift the scene and camera by 100 units.

## Limitations

- GPU linear blend skinning supports one four-influence set and up to 128 joints per skin. PBR supports skinned draws. The built-in unlit shader is static only.
- The caller supplies a local matrix per node or uses the rest pose. No clip sampling, playback, animation blending, morph targets or GPU instancing.
- One viewport at a time. No picking or shadow cascades.
- One directional shadow map follows the camera. Receivers outside its coverage are lit.
- Transparent objects are sorted per object and do not cast shadows.
- At most eight lights per frame.

## License

Mage's original contributions are [MIT licensed](LICENSE.md). Third-party libraries and assets keep their own licenses, listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Earlier tagged releases retain the license and notices that shipped with them.