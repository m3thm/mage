# MAGE v0.10.0 - Models, Normal Maps and Alpha Cutouts

A lightweight, experimental OpenGL renderer written in modern C++. [Repository](https://github.com/m3thm/mage)

## Features

- **Rendering:** submission-based forward renderer with fixed render passes, sorted draw queues, frustum culling and cached OpenGL state.
- **HDR and colour:** linear RGBA16F rendering with exposure, Reinhard tone mapping, sRGB-correct input and output, and 4x MSAA in the sandbox.
- **Lighting:** Phong shading with directional, point and spot lights, plus a camera-mounted flashlight.
- **Shadows:** 2048x2048 directional shadow map with 3x3 PCF filtering.
- **Models:** static glTF 2.0 `.gltf` and `.glb` with node transforms, PNG and JPEG textures and sampler settings. Missing tangents for normal maps are generated with MikkTSpace.
- **Materials:** opaque, alpha-cutout and alpha-blended materials, optionally double-sided, with base-colour, normal, metallic-roughness, occlusion and emissive textures, plus unlit rendering.
- **Environment and transparency:** cubemap skybox, generated procedurally by the sandbox, and back-to-front sorted alpha blending.
- **Resources:** renderer-owned GPU resources with typed generational handles and automatic cleanup.
- **Tools:** Dear ImGui diagnostics panel, debug lines and bounding-box visualization.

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
| F3 | Toggle UI / camera mode |
| Esc | Exit |

Press F3 to release the cursor and use the Diagnostics panel, then F3 again to return. Movement and the L, F1 and F2 shortcuts work only in camera mode.

## Diagnostics

- **Frame:** averaged frame interval and FPS. This is wall-clock time, not GPU time.
- **Renderer:** object, draw call, binding and state-change counts for the last frame. The ImGui overlay is not counted.
- **Lights and shadows:** toggle each light and shadow casting, and adjust depth and normal bias.
- **Presentation:** adjust exposure from 0.10 to 4.00.
- **Debug:** show the demo debug lines and object bounding boxes.

Debug lines and the overlay are drawn after presentation, so exposure, tone mapping and MSAA do not affect them.

## Limitations

- **Models:** static triangle meshes only. Files that use skinning, morph targets, meshopt compression or any required extension are rejected.
- **Ignored content:** animations, cameras, lights and optional extensions in a model are not applied. Animated models load in their static node pose.
- **Textures:** PNG or JPEG using the first UV set. External images must be inside the model's directory.
- **Shading:** metallic and roughness are approximated with Phong shading.
- **Cutouts:** small holes can disappear at a distance.
- **Shadows:** one directional light, in a fixed volume around the world origin. Transparent objects do not cast shadows.
- **Transparency:** sorted per object, so large overlapping surfaces can change order abruptly and intersecting surfaces are not sorted correctly.
- **Lights:** at most eight per frame.

Passing automated builds and CPU tests does not guarantee runtime compatibility with every GPU, driver or operating system.

## Troubleshooting

If Mage fails to launch, check that the archive is fully extracted, the build matches your OS and architecture, and your graphics drivers work. Run it from a terminal to see error messages.

## License

Mage's original contributions are licensed under the MIT License.
See LICENSE.md and THIRD_PARTY_NOTICES.md included with this release for applicable license terms and notices.