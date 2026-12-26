# MAGE

![Build Status](https://github.com/m3thm/mage/actions/workflows/build.yml/badge.svg?branch=main)

A lightweight, cross-platform OpenGL renderer written in C++17. Mage is a personal, learning-driven project that began with [LearnOpenGL](https://learnopengl.com/) and is evolving into an independent rendering framework, with the aim of becoming the foundation of a game engine.

![Mage viewport](.github/images/mage-screenshot-0.9.0.png)

## Features

- **Rendering:** submission-based forward renderer with Phong and unlit shaders, directional, point and spot lights, and a camera-mounted flashlight.
- **HDR pipeline:** RGBA16F linear scene target with exposure, Reinhard tone mapping and exact linear-to-sRGB display encoding in the presentation pass.
- **Colour management:** sRGB colour textures are decoded by the sampler, material and light colour inputs are linearized before lighting, and data textures remain linear.
- **Anti-aliasing:** optional multisampled HDR target with validated sample counts, colour resolve into a single-sample target and resize-safe recreation; the sandbox requests 4x MSAA.
- **Skyboxes:** six-face cubemap loading and renderer-owned GPU cubemaps, with a seamless skybox pass after opaque geometry using a less-or-equal depth test, depth writes disabled and rotation-only view coordinates. The sandbox generates its sky procedurally.
- **Transparency:** transparent queue sorted back to front with 64-bit depth-inverted sort keys, alpha blending in the linear HDR target and depth writes disabled during the pass.
- **Shadows:** directional shadow mapping into a 2048x2048 depth-only target with polygon offset, depth and normal bias and 3x3 PCF filtering. Shadow casters opt in with a render flag and only one directional light casts shadows per frame.
- **Static models:** glTF 2.0 `.gltf` and `.glb` with node transforms, PNG and JPEG textures, sampler settings and shared GPU resources. Mage uses the first UV set. Lighting uses a Phong approximation for metallic and roughness.
- **Normal maps:** the crystal uses a tangent-space normal map. Mage generates missing tangents with MikkTSpace for normal-mapped primitives.
- **Cutouts:** the two-sided sun lattice uses glTF `MASK`. Holes reveal the scene behind it and let light through the shadow map. With MSAA the colour pass uses alpha-to-coverage near edges. Shadow depth and single-sample rendering use a hard cutoff.
- **Materials:** shader handles, fixed render state including alpha blending, texture slots, base-colour textures, emissive colour and Phong surface parameters.
- **Resources:** renderer-owned GPU resources for meshes, textures, cubemaps and shaders, move-only RAII wrappers and typed generational handles.
- **Uniform buffers:** separate frame, lighting and material data, with per-draw model and normal matrices.
- **Geometry:** indexed procedural meshes including cube and quad builders, submesh ranges and local bounding boxes.
- **Architecture:** static engine library (`mage_engine`) with a separate sandbox, input, timing, fly camera and OpenGL diagnostics.
- **Render queues:** 64-bit opaque and transparent sort keys and resource-aware queue execution.
- **Render passes:** fixed shadow, opaque, skybox, transparent, presentation and debug-overlay passes driven by a data-only pass context and a narrow queue executor; each pass owns its targets.
- **State management:** cached OpenGL render state, back-face culling, blend-mode tracking and mirrored-transform handling.
- **Visibility:** world-space bounding boxes and conservative camera frustum culling.
- **Developer tools:** Dear ImGui 1.93.1 diagnostics panel with wall-clock frame timing, renderer statistics, light toggles, an exposure slider and UI/camera input modes.
- **Debug rendering:** world-space debug lines and wire boxes, including optional object bounding-box visualization, drawn on the default framebuffer after HDR presentation.

Built with OpenGL 3.3 Core, C++17, GLFW, GLAD, GLM, stb_image, cgltf, MikkTSpace, Dear ImGui 1.93.1 and CMake. Dependencies are included in `external/`.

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
| F3 | Toggle UI / camera mode |
| Esc | Exit |

Camera movement and the F1/F2/L shortcuts apply only in camera mode. Press F3 to release the cursor for the Diagnostics panel and F3 again to return.

## Roadmap

- [x] Engine and sandbox separation
- [x] Cross-platform application foundation
- [x] GPU resource ownership and generational handles
- [x] Renderer submission API, materials and uniform buffers
- [x] Render queues, state caching and frustum culling
- [x] Dear ImGui and diagnostics
- [x] Framebuffers, HDR, colour management, tone mapping and MSAA
- [x] Skyboxes, transparency and shadow mapping
- [x] glTF loading, normal mapping and cutout shadows
- [ ] PBR and image-based lighting

## License

Mage's original contributions are licensed under the MIT License.

Third-party libraries and demonstration assets retain their respective licenses. See [LICENSE.md](LICENSE.md) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
Earlier tagged releases retain the license and notices that accompanied those releases.
