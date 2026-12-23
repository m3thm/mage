# MAGE v0.6.0 - Development Tools

A lightweight, experimental OpenGL renderer written in modern C++. [Repository](https://github.com/m3thm/mage)

## Features

- **Renderer:** centralized resource ownership and submission-based forward rendering.
- **Lighting:** Phong shading with directional, point and spot lights, distance attenuation and a camera-mounted flashlight.
- **Materials:** shader-backed materials with texture slots, render state, uniform buffers and unlit rendering.
- **Geometry:** indexed procedural meshes, submeshes and local bounding boxes.
- **Resources:** typed generational handles and automatic GPU resource cleanup.
- **Architecture:** cross-platform application framework and executable-relative asset loading.
- **Diagnostics:** Dear ImGui 1.93.1 overlay with frame timing, renderer statistics, light toggles and input mode status.
- **Debug rendering:** batched world-space lines and wire boxes, including optional object bounding-box visualization.
- **Input modes:** F3 switches between captured-camera controls and cursor-released UI interaction.

## Getting Started

You need a 64-bit desktop system with an OpenGL-capable GPU and driver. Extract the whole archive, keeping the executable, `shaders` and `assets` together.

- **Windows:** run `sandbox.exe`. If runtime libraries are missing, install the [Visual C++ Redistributable](https://aka.ms/vc14/vc_redist.x64.exe).
- **macOS (ARM64 / x86-64):** run `./sandbox` in a terminal. The binaries are unsigned. Mage uses an OpenGL 4.1 Core context, and OpenGL is deprecated on macOS.
- **Linux (targets Ubuntu 24.04):** run `./sandbox` in a terminal. System graphics and windowing libraries are required.

## Controls

| Input | Action |
|---|---|
| W / A / S / D | Move (camera mode) |
| Mouse | Look around (camera mode) |
| Scroll wheel | Adjust field of view (camera mode) |
| L | Toggle flashlight (camera mode) |
| F1 / F2 | Solid / wireframe (camera mode) |
| F3 | Toggle UI / camera mode |
| Esc | Exit |

Press F3 to release the cursor and interact with the Diagnostics panel. Press F3 again to recapture the cursor. Camera and scene shortcuts apply only in camera mode.

## Diagnostics

- **Frame:** wall-clock frame interval and frames per second, averaged over a short sampling window. This is not GPU execution time.
- **Renderer:** submitted, queued, rendered, culled and skipped object counts, draw calls, shader/material/mesh bindings and OpenGL state changes for the last rendered frame. Debug-line draws are included when active; the ImGui overlay is not.
- **Lights:** toggle the directional light, point light and flashlight.
- **Debug:** toggle the demo debug box and floor line, and world-space axis-aligned boxes for enabled scene objects.

When debug geometry is submitted, it is uploaded and drawn in one batch after the opaque scene pass with depth testing disabled and depth writes disabled. It is drawn before the ImGui overlay. Lines are one pixel wide; thick lines and alpha blending are not implemented. The debug pass targets the default backbuffer and is intentionally separate from the future HDR pipeline.

## Troubleshooting

If Mage fails to launch, check that the archive is fully extracted, the build matches your OS and architecture, and your graphics drivers work. Run it from a terminal to see error messages.

## Status

Mage currently supports sorted opaque forward rendering, resource-binding reuse, cached OpenGL state, camera frustum culling, an interactive diagnostics panel, debug-line rendering and world-space bounding-box visualization.

The renderer supports a maximum of eight submitted lights per frame. Frame-interval readings are wall-clock measurements, not GPU execution time. Passing automated builds and CPU regression tests does not guarantee runtime compatibility with every GPU, driver or operating system.

## License

Mage's original contributions are licensed under the MIT License.
See LICENSE.md and THIRD_PARTY_NOTICES.md included with this release for applicable license terms and notices.