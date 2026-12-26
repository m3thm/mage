# MAGE v0.10.0 - Models, Normal Maps and Alpha Cutouts

A lightweight, experimental OpenGL renderer written in modern C++. [Repository](https://github.com/m3thm/mage)

## Features

- **Renderer:** centralized resource ownership and submission-based forward rendering into a linear HDR scene target through fixed render passes that own their targets.
- **HDR pipeline:** RGBA16F scene target with exposure, Reinhard tone mapping and exact sRGB display encoding in the presentation pass.
- **Colour management:** sRGB colour textures are decoded on sampling, material and light colours are linearized before lighting, and data textures remain linear.
- **Anti-aliasing:** optional multisampled HDR target with validated sample counts, colour resolve and automatic recreation on resize; the sandbox uses 4x MSAA.
- **Skyboxes:** six-face cubemap loading and renderer-owned GPU cubemaps with seamless sampling. The skybox is drawn after opaque geometry with a less-or-equal depth test, depth writes disabled and rotation-only view coordinates. The sandbox generates its sky procedurally at startup.
- **Transparency:** transparent geometry is drawn after the skybox into the linear HDR target, sorted back to front with 64-bit depth-inverted sort keys. Alpha blending uses source alpha and one-minus-source-alpha, depth testing remains enabled and depth writes are disabled for the pass; exposure, tone mapping and sRGB encoding are still applied once after blending.
- **Shadows:** a directional shadow pass renders opaque and masked shadow casters into a 2048x2048 depth-only target with polygon offset. The opaque pass samples it with 3x3 PCF filtering, slope-scaled depth bias and normal offset bias. Only one directional light casts shadows per frame and casters opt in with a render flag.
- **Lighting:** Phong shading with directional, point and spot lights, distance attenuation and a camera-mounted flashlight.
- **Static models:** glTF 2.0 `.gltf` and `.glb` with node transforms, PNG and JPEG textures, sampler settings and shared GPU resources. Mage uses the first UV set. Lighting uses a Phong approximation for metallic and roughness.
- **Normal maps:** the crystal uses a tangent-space normal map. Mage generates missing tangents with MikkTSpace for normal-mapped primitives.
- **Cutouts:** the two-sided sun lattice uses glTF `MASK`. Holes reveal the scene behind it and let light through the shadow map. With MSAA the colour pass uses alpha-to-coverage near edges. Shadow depth and single-sample rendering use a hard cutoff.
- **Materials:** shader-backed materials with texture slots, render state including alpha blending, uniform buffers and unlit rendering. Both Phong and unlit shaders test the product of texture alpha and base-colour factor alpha for masked materials.
- **Geometry:** indexed procedural meshes including cube and quad builders, submeshes and local bounding boxes.
- **Resources:** typed generational handles and automatic GPU resource cleanup.
- **Architecture:** fixed shadow, opaque, skybox, transparent, presentation and debug-overlay passes driven by a data-only pass context and a narrow queue executor, plus a cross-platform application framework and executable-relative asset loading.
- **Diagnostics:** Dear ImGui 1.93.1 overlay with frame timing, renderer statistics, light and shadow toggles, shadow bias controls, exposure control and input mode status.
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
- **Renderer:** submitted, queued, rendered, culled and skipped object counts, draw calls, shader/material/mesh bindings and OpenGL state changes for the last rendered frame. Opaque, shadow, skybox, transparent and active debug-line draws are included; the Dear ImGui overlay is not.
- **Lights:** toggle the directional light, point light and flashlight.
- **Shadows:** toggle shadow casting for the directional light and adjust depth bias and normal bias.
- **Presentation:** adjust exposure from 0.10 to 4.00. Exposure scales linear scene radiance before tone mapping.
- **Debug:** toggle the demo debug box and floor line, and world-space axis-aligned boxes for enabled scene objects.

In the sandbox, scene objects are rendered into an RGBA16F HDR target with 4x MSAA and resolved into a single-sample HDR target before presentation. Each frame runs in a fixed pass order: shadow depth when enabled, opaque geometry, the skybox, the transparent queue, presentation and finally the debug overlay. The presentation pass applies exposure, Reinhard tone mapping and linear-to-sRGB encoding exactly once. `GL_FRAMEBUFFER_SRGB` remains disabled so the output is not encoded twice.

When shadow casting is enabled on a directional light, the shadow pass renders opaque and masked objects flagged as shadow casters into a 2048x2048 depth-only target from the first such light. The light-space matrix and bias settings are stored in the shared light uniform buffer, and the shadow map is bound to texture unit 5. The orthographic shadow volume is fixed around the world origin rather than fitted to the camera, and only casters whose world-space bounds intersect it are queued. The opaque pass offsets the sampling position along the surface normal, subtracts a slope-scaled depth bias and compares nine neighbouring shadow-map texels for 3x3 PCF. The default depth bias is 0.0012 and the default normal bias is 0.02. Only one directional light can cast shadows per frame, point and spot lights cannot cast shadows, transparent objects do not cast shadows.

The skybox uses the depth test set to less-or-equal, with depth writes disabled and the view translation removed so the cube stays centred on the camera. Opaque geometry already in the depth buffer therefore occludes the sky, while the remaining background pixels show the cubemap. The skybox is drawn before transparency so transparent objects can blend over it.

Transparent items are sorted back to front by a 64-bit transparent sort key computed from the view depth of each item's world-space bounding-box centre. Depth testing stays enabled while the transparent pass forces depth writes off. Blending occurs in linear light before MSAA resolve and presentation. Ordering is per object, not per fragment: large overlapping transparent surfaces can change order abruptly at some viewing angles, intersecting transparent surfaces are not sorted correctly.

When debug geometry is submitted, it is uploaded and drawn in one batch after presentation on the default framebuffer with depth testing and depth writes disabled. Debug geometry and the Dear ImGui overlay are display-referred and are not affected by exposure, tone mapping, sRGB encoding or scene MSAA. Lines are one pixel wide and do not use alpha blending.

## Troubleshooting

If Mage fails to launch, check that the archive is fully extracted, the build matches your OS and architecture, and your graphics drivers work. Run it from a terminal to see error messages.

## Model limitations

The glTF importer targets static triangle meshes. Skinning, animation playback, morph targets and full PBR shading are outside this release. The importer expects local images inside the model directory. Alpha coverage correction reduces thinning in mask mipmaps, but small holes can disappear at coarse mip levels. Shadow resolution and multisampling can produce slight edge differences.

## Status

Mage currently supports fixed-order render passes (shadow, opaque, skybox, transparent, presentation and debug overlay), sorted opaque forward rendering, a back-to-front alpha-blended transparent queue, skybox rendering from cubemap resources, directional shadow mapping from a 2048x2048 depth-only target with 3x3 PCF filtering, linear HDR rendering with exposure and tone mapping, sRGB-correct colour input and output, validated MSAA with resize-safe target recreation, resource-binding reuse, cached OpenGL state, camera frustum culling, an interactive diagnostics panel, debug-line rendering and world-space bounding-box visualization.

The renderer supports a maximum of eight submitted lights per frame and one directional shadow-casting light. MSAA is configured at renderer initialization; the sandbox requests 4 samples. Transparent items are sorted per object; transparent objects do not cast shadows and the directional shadow volume is fixed around the world origin. Frame-interval readings are wall-clock measurements, not GPU execution time. Passing automated builds and CPU regression tests does not guarantee runtime compatibility with every GPU, driver or operating system.

## License

Mage's original contributions are licensed under the MIT License.
See LICENSE.md and THIRD_PARTY_NOTICES.md included with this release for applicable license terms and notices.