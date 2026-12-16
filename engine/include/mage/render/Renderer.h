#pragma once

#include <mage/core/Handle.h>
#include <mage/core/ResourcePool.h>

#include <mage/gfx/GpuMesh.h>
#include <mage/gfx/GpuTexture.h>
#include <mage/gfx/ShaderProgram.h>
#include <mage/render/Material.h>

#include <filesystem>

namespace mage {

    class Renderer {
    public:
        Renderer() = default;
        ~Renderer();

        Renderer(const Renderer&) = delete;
        Renderer& operator=(const Renderer&) = delete;

        Renderer(Renderer&&) = delete;
        Renderer& operator=(Renderer&&) = delete;

        bool init();
        void shutdown() noexcept;

        MeshHandle createMesh(const MeshData& data);
        TextureHandle createTexture(const TextureData& data);
        ShaderHandle createShader(const std::filesystem::path& vertexFile, const std::filesystem::path& fragmentFile);

        void destroy(MeshHandle handle) noexcept;
        void destroy(TextureHandle handle) noexcept;
        void destroy(ShaderHandle handle) noexcept;

        bool isAlive(MeshHandle handle) const noexcept;
        bool isAlive(TextureHandle handle) const noexcept;
        bool isAlive(ShaderHandle handle) const noexcept;

        MaterialHandle createMaterial(const MaterialDesc& desc);

        void destroy(MaterialHandle handle) noexcept;
        bool isAlive(MaterialHandle handle) const noexcept;
        bool isMaterialReady(MaterialHandle handle) const noexcept;

    private:
        ResourcePool<GpuMesh, MeshTag> m_Meshes;
        ResourcePool<GpuTexture, TextureTag> m_Textures;
        ResourcePool<ShaderProgram, ShaderTag> m_Shaders;
        ResourcePool<Material, MaterialTag> m_Materials;

        MaterialTextures m_DefaultTextures{};

        bool createDefaultTextures();
        bool materialResourcesAlive(const MaterialDesc& desc) const noexcept;

        bool m_Initialized = false;
    };

}