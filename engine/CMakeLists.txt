# Upstream C implementation, kept separate from Mage's C++ warning flags.
add_library(mage_mikktspace STATIC ../external/mikktspace/mikktspace.c)
target_include_directories(mage_mikktspace PUBLIC ../external/mikktspace)

add_library(mage_engine STATIC
    src/assets/GltfTangents.cpp
    src/assets/GltfTangents.h
    src/render/Camera.cpp
    src/assets/stb_image.cpp
    src/assets/cgltf.cpp
    src/assets/GltfLoader.cpp
    src/assets/GltfImage.cpp
    src/assets/GltfTextureFields.cpp
    src/assets/GltfImage.h

    include/mage/render/Camera.h
    include/mage/render/Light.h

    include/mage/core/Log.h

    include/mage/gfx/DebugOutput.h
    src/gfx/DebugOutput.cpp

    include/mage/core/Window.h
    src/core/Window.cpp
    
    include/mage/gfx/Context.h
    src/gfx/Context.cpp
    
    include/mage/core/Input.h
    src/core/Input.cpp
    
    include/mage/core/Time.h
    src/core/Time.cpp

    include/mage/render/FlyCameraController.h
    src/render/FlyCameraController.cpp
 
    include/mage/core/Application.h
    src/core/Application.cpp
    
    include/mage/gfx/FrameCommands.h
    src/gfx/FrameCommands.cpp
    
    include/mage/core/Paths.h
    src/core/Paths.cpp
    
    include/mage/core/Transform.h
    src/core/Transform.cpp
    
    include/mage/core/Vertex.h
    include/mage/core/AABB.h
    src/core/AABB.cpp
    
    include/mage/core/MeshData.h
    src/core/MeshData.cpp
    
    include/mage/core/MeshBuilder.h
    src/core/MeshBuilder.cpp
    
    include/mage/gfx/GpuMesh.h
    src/gfx/GpuMesh.cpp
    
    include/mage/gfx/ShaderProgram.h
    src/gfx/ShaderProgram.cpp
    
    include/mage/core/TextureData.h
    src/core/TextureData.cpp 
    
    include/mage/assets/ImageLoader.h
    src/assets/ImageLoader.cpp
    
    include/mage/gfx/GpuTexture.h
    src/gfx/GpuTexture.cpp
    
    include/mage/core/Handle.h
    include/mage/core/ResourcePool.h

    include/mage/render/Renderer.h
    src/render/Renderer.cpp
    
    include/mage/gfx/RenderState.h
    include/mage/render/Material.h

    include/mage/gfx/UniformBuffer.h
    src/gfx/UniformBuffer.cpp
    
    include/mage/render/UniformData.h
    include/mage/render/RenderView.h
    include/mage/render/RenderItem.h

    include/mage/render/DrawCommand.h
    src/render/DrawCommand.cpp
    
    include/mage/gfx/GlState.h
    src/gfx/GlState.cpp
    
    include/mage/core/Frustum.h
    src/core/Frustum.cpp
    
    include/mage/gfx/ImGuiLayer.h
    src/gfx/ImGuiLayer.cpp
    
    include/mage/gfx/DebugLineRenderer.h
    src/gfx/DebugLineRenderer.cpp
    
    include/mage/gfx/Framebuffer.h
    src/gfx/Framebuffer.cpp
    
    include/mage/gfx/FullscreenRenderer.h
    src/gfx/FullscreenRenderer.cpp
    
    include/mage/core/Color.h
    include/mage/core/CubemapData.h
    src/core/CubemapData.cpp

    include/mage/assets/CubemapLoader.h
    src/assets/CubemapLoader.cpp
 
    include/mage/gfx/GpuCubemap.h
    src/gfx/GpuCubemap.cpp
    
    include/mage/gfx/SkyboxRenderer.h
    src/gfx/SkyboxRenderer.cpp

    include/mage/render/QueueExecutor.h
    src/render/RenderPass.h
    src/render/RenderPasses.h
    src/render/RenderPasses.cpp

    include/mage/core/ModelData.h
    include/mage/core/MaskMips.h
    include/mage/assets/GltfLoader.h
    
    include/mage/render/ModelMaterial.h
    src/render/ModelMaterial.cpp

    include/mage/core/HdrImageData.h
    include/mage/gfx/EnvironmentBaker.h
    src/gfx/EnvironmentBaker.cpp

    src/render/RenderUtils.h
    include/mage/render/ResourceManager.h
    src/render/ResourceManager.cpp
)

target_include_directories(mage_engine PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_include_directories(mage_engine SYSTEM PUBLIC
    ${PROJECT_SOURCE_DIR}/external/glm
)

target_include_directories(mage_engine SYSTEM PRIVATE
    ${PROJECT_SOURCE_DIR}/external/cgltf
    ${PROJECT_SOURCE_DIR}/external/stb
)

target_link_libraries(mage_engine
    PUBLIC glad imgui
    PRIVATE glfw OpenGL::GL mage_mikktspace
)

mage_enable_warnings(mage_engine)