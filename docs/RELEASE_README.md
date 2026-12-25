# MAGE v0.7.0 - HDR and Anti-Aliasing

A lightweight, experimental OpenGL renderer written in modern C++. [Repository](https://github.com/m3thm/mage)

## Features

- **Renderer:** centralized resource ownership and submission-based forward rendering into a linear HDR scene target.
- **HDR pipeline:** RGBA16F scene target with exposure, Reinhard tone mapping and exact sRGB display encoding in the presentation pass.
- **Colour management:** sRGB colour textures are decoded on sampling, material and light colours are linearized before lighting, and data textures remain linear.
- **Anti-aliasing:** optional multisampled HDR target with validated sample counts, colour resolve and automatic recreation on resize; the sandbox uses 4x MSAA.
- **Lighting:** Phong shading with directional, point and spot lights, distance attenuation and a camera-mounted flashlight.
- **Materials:** shader-backed materials with texture slots, render state, uniform buffers and unlit rendering.
- **Geometry:** indexed procedural meshes, submeshes and local bounding boxes.
- **Resources:** typed generational handles and automatic GPU resource cleanup.
- **Architecture:** cross-platform application framework and executable-relative asset loading.
- **Diagnostics:** Dear ImGui 1.93.1 overlay with frame timing, renderer statistics, light toggles, exposure control and input mode status.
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
- **Presentation:** adjust exposure from 0.10 to 4.00. Exposure scales linear scene radiance before tone mapping.
- **Debug:** toggle the demo debug box and floor line, and world-space axis-aligned boxes for enabled scene objects.

In the sandbox, scene objects are rendered into an RGBA16F HDR target with 4x MSAA and resolved into a single-sample HDR target before presentation. The presentation pass applies exposure, Reinhard tone mapping and linear-to-sRGB encoding exactly once. `GL_FRAMEBUFFER_SRGB` remains disabled so the output is not encoded twice.

When debug geometry is submitted, it is uploaded and drawn in one batch after presentation on the default framebuffer with depth testing and depth writes disabled. Debug geometry and the ImGui overlay are display-referred and are not affected by exposure, tone mapping, sRGB encoding or scene MSAA. Lines are one pixel wide; thick lines and alpha blending are not implemented.

## Troubleshooting

If Mage fails to launch, check that the archive is fully extracted, the build matches your OS and architecture, and your graphics drivers work. Run it from a terminal to see error messages.

## Status

Mage currently supports sorted opaque forward rendering, linear HDR rendering with exposure and tone mapping, sRGB-correct colour input and output, validated MSAA with resize-safe target recreation, resource-binding reuse, cached OpenGL state, camera frustum culling, an interactive diagnostics panel, debug-line rendering and world-space bounding-box visualization.

The renderer supports a maximum of eight submitted lights per frame. MSAA is configured at renderer initialization; the sandbox requests 4 samples. Frame-interval readings are wall-clock measurements, not GPU execution time. Passing automated builds and CPU regression tests does not guarantee runtime compatibility with every GPU, driver or operating system.

## License

Mage's original contributions are licensed under the MIT License.
See LICENSE.md and THIRD_PARTY_NOTICES.md included with this release for applicable license terms and notices.