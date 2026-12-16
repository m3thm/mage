# MAGE v0.3.0 — Resource Foundations

A lightweight, experimental OpenGL renderer written in modern C++. [Repository](https://github.com/m3thm/mage)

## Features

- **Rendering:** multi-light Phong forward rendering, textured materials, indexed geometry, solid and wireframe modes
- **Camera:** quaternion fly camera, frame-rate-independent movement and flashlight
- **Geometry:** structured vertices, procedural cubes, submesh ranges and local bounding boxes
- **Resources:** automatic GPU resource cleanup, pooled typed handles and stale-handle detection
- **Architecture:** cross-platform app framework, independent image decoding and executable-relative asset loading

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

Early development release. Next up: a renderer submission API and uniform buffers. Passing automated builds do not guarantee it will run on every GPU, driver or OS.

Developed by [m3thm](https://github.com/m3thm). See `LICENSE.md` and `THIRD_PARTY_NOTICES.md` for licensing. Report bugs on [GitHub Issues](https://github.com/m3thm/mage/issues).