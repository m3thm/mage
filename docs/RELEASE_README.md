# MAGE v0.13.0 — Editor readiness

A C++17 OpenGL renderer. [Repository](https://github.com/m3thm/mage)

## What's new

Press **F3** to use Diagnostics. Choose **Material lab** for the sphere grid or **Model scene** for the helmet, flowers and glass.

- Enable **Viewport window** to resize or collapse the scene panel. Disable it to return to the full window.
- Open **Material editor** to edit base colour and alpha, metallic, roughness, emission, blend mode and cutoff. Edits affect all instances sharing a material and reset on restart.
- Enable the directional light and **Shadows**. The shadow box follows the camera. Smaller widths give sharper shadows over a smaller area. Shadows start off in the lab and on in the model scene.
- Use **Debug line** to check overlay placement. **Far shadow test** moves the model scene and camera 100 units along X.

This release supports a single viewport. Picking, cascades and skeletal animation remain out of scope.

## Renderer Features

- **Rendering:** forward renderer with fixed passes, sorted draw queues, frustum culling and state caching.
- **HDR and colour:** linear HDR, sRGB-correct input/output, exposure, Reinhard tone mapping and 4x MSAA in the sandbox.
- **Lighting:** directional, point and spot lights, plus diffuse and specular IBL. The material lab uses a directional light and camera flashlight.
- **Shadows:** directional shadow maps with 3x3 PCF.
- **Models:** static glTF 2.0 (.gltf/.glb) with node transforms, texture samplers and MikkTSpace tangents.
- **Materials:** opaque, cutout, blended, double-sided and unlit, with base-colour, normal, metallic-roughness, occlusion and emissive textures.
- **Resources:** renderer-owned GPU resources with generational handles and automatic cleanup.
- **Tools:** Dear ImGui diagnostics, environment previews and debug drawing.

## Getting Started

Requires a 64-bit desktop system with a compatible OpenGL GPU and driver. Extract the whole archive and keep the executable, assets folder, shaders folder and license files together.

- **Windows:** run sandbox.exe. If runtime libraries are missing, install the [Visual C++ Redistributable](https://aka.ms/vc14/vc_redist.x64.exe).
- **macOS (ARM64 / x86-64):** run ./sandbox in a terminal. Binaries are unsigned. Uses OpenGL 4.1 Core (OpenGL is deprecated on macOS).
- **Linux (targets Ubuntu 24.04):** run ./sandbox in a terminal. System graphics and windowing libraries are required.

Startup preprocessing may take several seconds.

## Material Lab

25 spheres share a base colour. Roughness varies by column (0.05 to 1.0) and metallic by row (0.0 to 1.0).

- Smooth surfaces show sharp highlights and reflections; rough surfaces spread them.
- Dielectrics receive diffuse and specular lighting.
- Metals rely on specular reflections for environment lighting.

To inspect IBL alone, press F3 and disable Directional light and Flashlight. Diffuse and Specular IBL toggle independently.

### Optional HDR environment

A procedural sky is used if no HDR file is present. For your own, place a 2:1 Radiance HDR panorama (up to 8192 × 4096) next to the executable:

```text
sandbox.exe      (sandbox on Linux/macOS)
shaders/
assets/
    models/
        SciFiHelmet.glb
        GlassVaseFlowers_single.glb
        floor/
    environments/
        workshop.hdr
README.md
LICENSE.md
THIRD_PARTY_NOTICES.md
```

Restart after adding or replacing it.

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

F3 releases the cursor for the Diagnostics panel. Movement, L, F1 and F2 work only in camera mode.

Passing automated builds and CPU tests doesn't guarantee compatibility with every GPU, driver or OS.

## Troubleshooting

If Mage won't launch, check that the archive is fully extracted, the build matches your OS and architecture, and graphics drivers work. Run from a terminal to see errors. If HDR loading fails, check the format and aspect ratio, or move the file out to use the procedural sky.

## License

Mage's original contributions are MIT licensed. See the included LICENSE.md and THIRD_PARTY_NOTICES.md for applicable terms and notices.