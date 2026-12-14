# MAGE v0.2.0 — Cross-Platform Renderer Foundation

A lightweight, experimental OpenGL renderer written in modern C++, focused on building a reusable real-time rendering framework from the ground up.

**Repository:** [github.com/m3thm/mage](https://github.com/m3thm/mage)

## Features
- **Rendering:** Multi-light Phong forward rendering (directional, point, and spot lights), textured 3D geometry, and solid/wireframe modes.
- **Camera & Lighting:** Frame-rate-independent fly camera with a camera-mounted flashlight.
- **Architecture:** Cross-platform application infrastructure and portable asset loading.

## Getting Started

1. Extract the entire release archive into a folder of your choice, keeping the executable, `shaders`, and `assets` directories together.
2. Ensure your system has a compatible 64-bit OS, a graphical desktop environment, and updated OpenGL GPU drivers.
3. Run the sandbox executable (no compiler or source checkout required):

- **Windows:** Run `sandbox.exe`. If runtime libraries are missing, install the [Visual C++ Redistributable](https://aka.ms/vc14/vc_redist.x64.exe).
- **macOS (ARM64 / x86-64):** Run `./sandbox` in the terminal. *Note: Requests an OpenGL 4.1 Core context (deprecated on macOS); development binaries are unsigned.*
- **Linux (Ubuntu 24.04 target):** Run `./sandbox` in the terminal.

## Controls

| Input | Action |
| :--- | :--- |
| **W / A / S / D** | Move forward / left / backward / right |
| **Mouse** | Look around |
| **Scroll Wheel** | Adjust field of view |
| **L** | Toggle flashlight |
| **F1 / F2** | Solid / Wireframe rendering |
| **Esc** | Exit application |

## Troubleshooting
If Mage fails to launch, ensure the full archive is extracted with `shaders` and `assets` beside the binary, verify you downloaded the right OS/architecture build, update your GPU drivers, and run the binary from a terminal to check diagnostic logs.

## Status & Credits
- **Status:** Early development release. Platform infrastructure is complete; work is progressing toward structured GPU resource management and render submission. Automated builds are verified on Windows, Linux, and macOS (Intel & Apple Silicon).
- **Credits:** Developed by [m3thm](https://github.com/m3thm).
- **License & Issues:** See `LICENSE.md` and `THIRD_PARTY_NOTICES.md` for licensing. Report bugs at [GitHub Issues](https://github.com/m3thm/mage/issues).