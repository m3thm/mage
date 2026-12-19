# MAGE v0.4.0 — Renderer v0

A lightweight, experimental OpenGL renderer written in modern C++. [Repository](https://github.com/m3thm/mage)

## Features

- **Renderer:** centralized resource ownership and submission-based forward rendering.
- **Lighting:** Phong shading with directional, point and spot lights, distance attenuation and a camera-mounted flashlight.
- **Materials:** shader-backed materials with texture slots, render state, uniform buffers and unlit rendering.
- **Geometry:** indexed procedural meshes, submeshes and local bounding boxes.
- **Resources:** typed generational handles and automatic GPU resource cleanup.
- **Architecture:** cross-platform application framework and executable-relative asset loading.

## Getting Started

You need a 64-bit desktop system with an OpenGL-capable GPU and driver. Extract the whole archive, keeping the executable, `shaders` and `assets` together.

- **Windows:** run `sandbox.exe`. If runtime libraries are missing, install the [Visual C++ Redistributable](https://aka.ms/vc14/vc_redist.x64.exe).
- **macOS (ARM64 / x86-64):** run `./sandbox` in a terminal. The binaries are unsigned. Mage uses an OpenGL 4.1 Core context, and OpenGL is deprecated on macOS.
- **Linux (targets Ubuntu 24.04):** run `./sandbox` in a terminal. System graphics and windowing libraries are required.

## Controls

| Input | Action |
|---|---|
| W / A / S / D | Move |
| Mouse | Look around |
| Scroll wheel | Adjust field of view |
| L | Toggle flashlight |
| F1 / F2 | Solid / wireframe |
| Esc | Exit |

## Troubleshooting

If Mage fails to launch, check that the archive is fully extracted, the build matches your OS and architecture, and your graphics drivers work. Run it from a terminal to see error messages.

## Status

Renderer v0 is an experimental architectural milestone.
The renderer currently supports opaque forward rendering with a maximum of eight submitted lights per frame. Render queues, state caching, frustum culling, advanced colour management, shadows and PBR are planned for later milestones.
Passing automated builds do not guarantee runtime compatibility with every GPU, driver or operating system.
Next up: render queues, state caching and frustum culling.

## License

Mage's original contributions are licensed under the MIT License.

See LICENSE.md and THIRD_PARTY_NOTICES.md included with
this release for applicable license terms and notices.