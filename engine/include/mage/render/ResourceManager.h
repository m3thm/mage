#pragma once

#include <mage/core/Handle.h>
#include <mage/core/ResourcePool.h>
#include <mage/gfx/GpuMesh.h>
#include <mage/gfx/GpuTexture.h>
#include <mage/gfx/ShaderProgram.h>
#include <mage/render/Material.h>
#include <mage/gfx/UniformBuffer.h>
#include <mage/gfx/GlState.h>
#include <mage/gfx/GpuCubemap.h>
#include <mage/core/ModelData.h>
#include <mage/core/HdrImageData.h>

#include <vector>
#include <unordered_map>
#include <array>
#include <cstddef>
#include <optional>
#include <filesystem>

namespace mage {
    class ResourceManager {
        friend class Renderer;
        explicit ResourceManager(gfx::GlState& state) noexcept : m_GlState(state) {}
        ~ResourceManager() = default;
        bool init();
        void shutdown() noexcept;

        gfx::GlState& m_GlState;
        bool m_Initialized = false;
        bool m_FrameActive = false;
        float m_AnisotropyLimit = 1.0f;
        float m_Anisotropy = 1.0f;

    public:
        ResourceManager(const ResourceManager&) = delete;
        ResourceManager& operator=(const ResourceManager&) = delete;

        // Call between frames. Applies to existing and future mipmapped material textures.
        bool setAnisotropy(float level);
        float anisotropy() const noexcept { return m_Anisotropy; }
        float maxAnisotropy() const noexcept { return m_AnisotropyLimit; }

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
        // All instances of the same model share its material handles.
        std::optional<MaterialDesc> getMaterial(MaterialHandle handle) const;
        bool updateMaterial(MaterialHandle handle, const MaterialDesc& desc);

        bool isAlive(MaterialHandle handle) const noexcept;
        bool isMaterialReady(MaterialHandle handle) const noexcept;

        struct ModelPrimitiveResource {
            MeshHandle mesh{};
            MaterialHandle material{};
        };

        // Borrowed until the next create, destroy or shutdown. Copy for longer use.
        // The model owns the primitive handles. Never destroy them independently.
        // Null indicates a stale handle or an invalid mesh index.
        const std::vector<ModelNode>* modelNodes(ModelHandle model) const noexcept;
        const std::vector<ModelSkin>* modelSkins(ModelHandle model) const noexcept;
        const std::vector<ModelPrimitiveResource>* meshPrimitives(
            ModelHandle model, std::size_t meshIndex) const noexcept;

    private:
        std::optional<Material> prepareMaterial(const MaterialDesc& desc);
        struct ModelMeshResource {
            std::vector<ModelPrimitiveResource> primitives;
        };

        struct ModelResource {
            std::vector<ModelMeshResource> meshes;
            std::vector<ModelNode> nodes;
            std::vector<ModelSkin> skins;
            std::vector<TextureHandle> ownedTextures;
            std::vector<MeshHandle> ownedMeshes;
            std::vector<MaterialHandle> ownedMaterials;
        };

        ResourcePool<ModelResource, ModelTag> m_Models;
        ResourcePool<GpuMesh, MeshTag> m_Meshes;
        ResourcePool<GpuTexture, TextureTag> m_Textures;
        ResourcePool<GpuCubemap, CubemapTag> m_Cubemaps;

        struct ShaderFamily {
            ShaderSources sources;
            // Index = HAS_NORMAL_MAP | (ALPHA_TEST << 1). Slot zero is the base program.
            std::array<ShaderHandle, 8> variants{};
        };

        ShaderHandle buildShader(const ShaderSources& sources, bool normalMapped, bool alphaTested = false, bool skin = false);
        ResourcePool<ShaderProgram, ShaderTag> m_Shaders;
        // Base shader slots own their cached variants until destroy/shutdown.
        std::unordered_map<std::uint32_t, ShaderFamily> m_ShaderFamilies;
        ResourcePool<Material, MaterialTag> m_Materials;

        MaterialTextures m_DefaultTextures{};

        bool createDefaultTextures();
        bool materialResourcesAlive(const MaterialDesc& desc) const noexcept;

    };
}