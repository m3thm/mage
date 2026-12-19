# Third-Party Notices

Mage includes third-party software, educational material and assets. These remain the property of their copyright holders and subject to their original license terms.

## Libraries

### [GLFW](https://github.com/glfw/glfw)

Copyright © 2002–2006 Marcus Geelnard  
Copyright © 2006–2019 Camilla Löwy  
License: [zlib](licenses/GLFW.txt)

### [GLAD](https://github.com/Dav1dde/glad)

Loader generated with GLAD 0.1.36 (OpenGL 3.3 Core, GL_KHR_debug).  
Generator copyright © 2013–2021 David Herberth.  
Licenses ([details](licenses/GLAD.txt)): generator MIT; generated loader [CC0 1.0](licenses/CC0-1.0.txt), selected from the upstream alternatives. The underlying Khronos specifications are licensed separately.

### [Khronos Group](https://www.khronos.org/)

OpenGL specifications, declarations and platform definitions used by the GLAD loader ([OpenGL](https://github.com/KhronosGroup/OpenGL-Registry) and [EGL](https://github.com/KhronosGroup/EGL-Registry) registries).  
Copyright © The Khronos Group Inc.  
Licenses: [Apache 2.0](licenses/APACHE-2.0.txt) for relevant registry specifications; [original permissive license](licenses/KHRONOS.txt) for `khrplatform.h`.

### [GLM](https://github.com/g-truc/glm)

Copyright © 2005 – G-Truc Creation.  
License: [MIT](licenses/GLM.txt), selected from the upstream dual license.

### [stb_image](https://github.com/nothings/stb)

Copyright © 2017 Sean Barrett and contributors.  
License: [MIT](licenses/STB_IMAGE.txt), selected from the upstream dual license.

## LearnOpenGL

Mage began by following the [LearnOpenGL](https://learnopengl.com/) tutorials by [Joey de Vries](https://joeydevries.com/) ([@JoeyDeVriez](https://twitter.com/JoeyDeVriez)).  
Copyright © Joey de Vries. [Source](https://github.com/JoeyDeVries/LearnOpenGL) · [Licensing information](https://learnopengl.com/About)

- Code samples: [CC BY-NC 4.0](licenses/CC-BY-NC-4.0.txt), unless otherwise specified
- Images and videos authored and licensed by LearnOpenGL: [CC BY 4.0](licenses/CC-BY-4.0.txt)

Mage adapts tutorial material on [initialization](https://learnopengl.com/Getting-started/Hello-Window), geometry, shaders, [camera math](https://learnopengl.com/Getting-started/Camera), materials, [textures](https://learnopengl.com/Getting-started/Textures) and [lighting](https://learnopengl.com/Lighting/Multiple-lights) ([lighting maps](https://learnopengl.com/Lighting/Lighting-maps)). It has been modified and reorganized, adding resource-owning abstractions, platform infrastructure, an independent application lifecycle and cross-platform builds.

As of v0.3.0, transformations, camera orientation, procedural geometry, indexed meshes, shader and texture ownership, image decoding and resource management have independent implementations. Some tutorial-derived material remains, particularly in lighting shaders, materials, light uniform uploads, the sandbox scene and rendering logic. Attribution and license requirements are retained while it is replaced.
During Renderer v0 development, Mage replaced its previous material and light representations, uniform upload logic, lighting shaders, sandbox rendering loop and demonstration scene with independently developed implementations. The legacy rendering headers and shaders were removed. LearnOpenGL continues to serve as an educational reference for graphics programming concepts.
The project's earlier platform and initialization code remains subject to a provenance review. These replacements do not constitute a complete provenance audit or establish commercial licensing clearance.

## Demonstration Textures

[`Wood_Crate_001_basecolor.jpg`](https://3dtextures.me/2021/02/12/wood-crate-001/): [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/)