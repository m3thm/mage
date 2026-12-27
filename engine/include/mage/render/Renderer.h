#pragma once

#include <mage/core/Handle.h>
#include <mage/core/ResourcePool.h>
#include <mage/render/QueueExecutor.h>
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
#include <mage/gfx/GpuCubemap.h>
#include <mage/core/ModelData.h>
#include <mage/core/HdrImageData.h>

#include <vector>
#include <unordered_map>
#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <filesystem>

namespace mage {
    class RenderPass;
    class ShadowPass;
    class OpaquePass;

    struct ShadowSettings {
        float depthBias = 0.0012f;
        float normalBias = 0.02f;
    };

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

    class Renderer : private QueueExecutor {
    public:
        Renderer();
        ~Renderer();

        Renderer(const Renderer&) = delete;
        Renderer& operator=(const Renderer&) = delete;

        Renderer(Renderer&&) = delete;
        Renderer& operator=(Renderer&&) = delete;

        bool init(int sampleCount = 1);
        void shutdown() noexcept;

        MeshHandle createMesh(const MeshData& data);
        ModelHandle createModel(const ModelData& data, ShaderHandle shader);
        TextureHandle createTexture(const TextureData& data);
        CubemapHandle createCubemap(const CubemapData& data);
        CubemapHandle createHdrCubemap(const HdrImageData& image, int faceSize = 512);
        CubemapHandle createIrradianceCubemap(CubemapHandle source);
        CubemapHandle createPrefilteredCubemap(CubemapHandle source);
        ShaderHandle createShader(const std::filesystem::path& vertexFile, const std::filesystem::path& fragmentFile);

        void destroy(MeshHandle handle) noexcept;
        void destroy(ModelHandle handle) noexcept;
        void destroy(TextureHandle handle) noexcept;
        void destroy(CubemapHandle handle) noexcept;
        void destroy(ShaderHandle handle) noexcept;
        void destroy(MaterialHandle handle) noexcept;

        bool isAlive(MeshHandle handle) const noexcept;
        bool isAlive(ModelHandle handle) const noexcept;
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

        // Shader-side shadow bias. Polygon offset is fixed in ShadowPass.
        bool setShadowSettings(const ShadowSettings& settings);

        ShadowSettings getShadowSettings() const noexcept {
            return m_ShadowSettings;
        }

        bool beginFrame(const RenderView& view);
        bool submitLight(const Light& light);
        bool submit(const RenderItem& item);

        // Submits every drawable primitive of every model node. Node transforms
        // are composed with rootTransform. Returns false without submitting
        // anything if the model or any transform is invalid.
        bool submitModel(
            ModelHandle model, 
            const glm::mat4 & rootTransform = glm::mat4{ 1.0f }, 
            std::uint32_t flags = RenderFlags::CastsShadow);

        bool submitDebugLine(const glm::vec3& from, const glm::vec3& to, const glm::vec3& color);
        bool submitDebugBox(const AABB& bounds, const glm::vec3& color);
        bool endFrame();

        RendererStats getStats() const noexcept {
            return m_Stats;
        }

    private:
        struct ModelPrimitiveResource {
            MeshHandle mesh{};
            MaterialHandle material{};
        };
        
        struct ModelMeshResource {
            std::vector<ModelPrimitiveResource> primitives;    
        };
        
        struct ModelNodeResource {
            glm::mat4 world{ 1.0f };
            std::size_t mesh = 0;    
        };
        
        struct ModelResource {
            std::vector<ModelMeshResource> meshes;
            std::vector<ModelNodeResource> nodes;
            std::vector<TextureHandle> ownedTextures;
            std::vector<MeshHandle> ownedMeshes;
            std::vector<MaterialHandle> ownedMaterials;    
        };
        
        ResourcePool<ModelResource, ModelTag> m_Models;
        ResourcePool<GpuMesh, MeshTag> m_Meshes;
        ResourcePool<GpuTexture, TextureTag> m_Textures;
        ResourcePool<GpuCubemap, CubemapTag> m_Cubemaps;
        GpuTexture m_BrdfLut;

        struct ShaderFamily {
            ShaderSources sources;
            // Index = HAS_NORMAL_MAP | (ALPHA_TEST << 1). Slot zero is the base program.
            std::array<ShaderHandle, 4> variants{};
        };

        ShaderHandle buildShader(const ShaderSources& sources, bool normalMapped, bool alphaTested = false);
        ResourcePool<ShaderProgram, ShaderTag> m_Shaders;
        // Base shader slots own their cached variants until destroy/shutdown.
        std::unordered_map<std::uint32_t, ShaderFamily> m_ShaderFamilies;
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
        std::vector<DrawCommand> m_ShadowQueue;
        std::vector<Light> m_Lights;

        ShadowSettings m_ShadowSettings{};
        int m_ShadowLightIndex = -1;
        glm::mat4 m_ShadowViewProjection{ 1.0f };

        ShaderProgram m_ShadowShader;
        ShaderProgram m_MaskedShadowShader;

        bool prepareShadow();
        bool buildQueues();
        void execute(const std::vector<DrawCommand>& queue, QueueKind kind, gfx::GlState& state, RendererStats& stats) override;
        void executeShadowQueue(const std::vector<DrawCommand>& queue, gfx::GlState& state, RendererStats& stats);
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

        // Fixed execution order. The passes own their own render targets.
        std::vector<std::unique_ptr<RenderPass>> m_Passes;
        ShadowPass* m_ShadowPass = nullptr;
        OpaquePass* m_OpaquePass = nullptr;

        gfx::DebugLineRenderer m_DebugLines;
    };

}