#pragma once

#include <mage/core/Handle.h>
#include <mage/core/ResourcePool.h>
#include <mage/gfx/GpuMesh.h>
#include <mage/gfx/GpuTexture.h>
#include <mage/gfx/ShaderProgram.h>
#include <mage/render/Material.h>
#include <mage/render/RenderView.h>
#include <mage/render/RenderItem.h>
#include <mage/render/Light.h>
#include <mage/render/DrawCommand.h>
#include <mage/gfx/UniformBuffer.h>
#include <mage/gfx/GlState.h>
#include <mage/gfx/DebugLineRenderer.h>
#include <mage/gfx/Framebuffer.h>
#include <mage/gfx/FullscreenRenderer.h>
#include <mage/gfx/GpuCubemap.h>
#include <mage/gfx/SkyboxRenderer.h>

#include <vector>
#include <cstddef>
#include <optional>
#include <filesystem>

namespace mage {

    struct RendererStats {
        std::size_t submittedItems = 0;
        std::size_t queuedItems = 0;
        std::size_t renderedItems = 0;
        std::size_t skippedItems = 0;

        std::size_t frustumCulled = 0;

        std::size_t drawCalls = 0;
        std::size_t shaderBinds = 0;
        std::size_t materialBinds = 0;
        std::size_t meshBinds = 0;
        std::size_t stateChanges = 0;
    };

    class Renderer {
    public:
        Renderer() = default;
        ~Renderer();

        Renderer(const Renderer&) = delete;
        Renderer& operator=(const Renderer&) = delete;

        Renderer(Renderer&&) = delete;
        Renderer& operator=(Renderer&&) = delete;

        bool init(int sampleCount = 1);
        void shutdown() noexcept;

        MeshHandle createMesh(const MeshData& data);
        TextureHandle createTexture(const TextureData& data);
        CubemapHandle createCubemap(const CubemapData& data);
        ShaderHandle createShader(const std::filesystem::path& vertexFile, const std::filesystem::path& fragmentFile);

        void destroy(MeshHandle handle) noexcept;
        void destroy(TextureHandle handle) noexcept;
        void destroy(CubemapHandle handle) noexcept;
        void destroy(ShaderHandle handle) noexcept;
        void destroy(MaterialHandle handle) noexcept;

        bool isAlive(MeshHandle handle) const noexcept;
        std::optional<AABB> getMeshBounds(MeshHandle handle) const noexcept;
        bool isAlive(TextureHandle handle) const noexcept;
        bool isAlive(CubemapHandle handle) const noexcept;
        bool isAlive(ShaderHandle handle) const noexcept;

        MaterialHandle createMaterial(const MaterialDesc& desc);

        bool isAlive(MaterialHandle handle) const noexcept;
        bool isMaterialReady(MaterialHandle handle) const noexcept;

        void onResize(int width, int height);

        void setWireframe(bool enabled) noexcept;

        // Selects the cubemap drawn behind opaque geometry. An invalid handle clears it.
        bool setSkybox(CubemapHandle cubemap);

        bool beginFrame(const RenderView& view);
        bool submitLight(const Light& light);
        bool submit(const RenderItem& item);
        bool submitDebugLine(const glm::vec3& from, const glm::vec3& to, const glm::vec3& color);
        bool submitDebugBox(const AABB& bounds, const glm::vec3& color);
        bool endFrame();

        RendererStats getStats() const noexcept {
            return m_Stats;
        }

    private:
        ResourcePool<GpuMesh, MeshTag> m_Meshes;
        ResourcePool<GpuTexture, TextureTag> m_Textures;
        ResourcePool<GpuCubemap, CubemapTag> m_Cubemaps;
        ResourcePool<ShaderProgram, ShaderTag> m_Shaders;
        ResourcePool<Material, MaterialTag> m_Materials;

        MaterialTextures m_DefaultTextures{};

        bool createDefaultTextures();
        bool materialResourcesAlive(const MaterialDesc& desc) const noexcept;

        bool m_Initialized = false;

        UniformBuffer m_FrameUniforms;
        UniformBuffer m_LightUniforms;

        RenderView m_View;
        std::vector<RenderItem> m_Items;
        std::vector<DrawCommand> m_OpaqueQueue;
        std::vector<DrawCommand> m_TransparentQueue;
        std::vector<Light> m_Lights;

        enum class QueueKind {
            Opaque,
            Transparent
        };

        bool buildQueues();
        void executeQueue(const std::vector<DrawCommand>& queue, QueueKind kind);
        bool recreateTargets(int width, int height);
        bool hasValidTargets() const noexcept;

        int m_Width = 0;
        int m_Height = 0;
        int m_SampleCount = 1;

        bool m_FrameActive = false;
        bool m_Wireframe = false;
        CubemapHandle m_SkyboxCubemap{};

        RendererStats m_Stats{};
        gfx::GlState m_GlState;
        gfx::Framebuffer m_SceneTarget;
        gfx::Framebuffer m_ResolveTarget;
        gfx::FullscreenRenderer m_Presentation;
        gfx::SkyboxRenderer m_Skybox;
        gfx::DebugLineRenderer m_DebugLines;
    };

}