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

Press **F3** and choose **Scene**. All three scenes load at startup. Switching resets the camera.

- **Material lab** shows 25 spheres with a shared mesh, with roughness increasing left to right and metallic increasing top to bottom.

- **Model Showcase** displays a sci-fi helmet and vase on a tiled floor. Look for leaf cutouts, blended glass and normal mapping.

- **Skinning Lab** draws two copies of one KayKit Mage. The left uses the rest pose. Rotate the head, torso, arms or elbow of the right Mage. Enable **Posed bounds** to see the camera and shadow culling boxes. **Reset pose** restores the authored transforms. Materials are shared across both copies. Keep the assets/models directory beside the executable.

Use Diagnostics to adjust lighting, sky preview and exposure (disable both direct lights to isolate environment lighting), or **L** to toggle the flashlight in camera mode.

### Editor controls

Press **F3** and enable **Viewport window** for a resizable scene panel. Collapse it to pause scene draws. **Material editor** changes the selected sphere or model material. Every instance of a model shares its materials. Edits last until exit. **Shadows** starts off in the lab and on in the model scene. **Shadow box width** trades coverage for detail. **Far shadow test** moves the model scene and camera together by 100 units.

## Limitations

- GPU linear blend skinning supports one four-influence set and up to 128 joints per skin. PBR supports skinned draws. The built-in unlit shader is static only.
- The caller supplies a local matrix per node or uses the rest pose. No clip sampling, playback, animation blending, morph targets or GPU instancing.
- One viewport at a time. No picking or shadow cascades.
- One directional shadow map follows the camera. Receivers outside its coverage are lit.
- Transparent objects are sorted per object and do not cast shadows.
- At most eight lights per frame.

## License

Mage's original contributions are [MIT licensed](LICENSE.md). Third-party libraries and assets keep their own licenses, listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Earlier tagged releases retain the license and notices that shipped with them.