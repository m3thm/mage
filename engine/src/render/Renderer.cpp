#include <mage/render/Renderer.h>
#include <mage/core/Log.h>

#include <utility>
#include <cmath>

namespace mage {

    Renderer::~Renderer() {
        shutdown();
    }

    bool Renderer::init() {
        if (m_Initialized) {
            Log::error("Renderer is already initialized");
            return false;
        }

        m_Initialized = true;

        try {
            if (!createDefaultTextures()) {
                Log::error("Failed to create default textures");

                shutdown();

                return false;
            }
        }
        catch (...) {
            shutdown();
            throw;
        }

        return true;
    }

    void Renderer::shutdown() noexcept {
        if (!m_Initialized) {
            return;
        }

        m_Materials.clear();

        m_DefaultTextures = {};

        m_Shaders.clear();
        m_Textures.clear();
        m_Meshes.clear();

        m_Initialized = false;
    }
    
    MeshHandle Renderer::createMesh(const MeshData& data) {
        if (!m_Initialized) {
            Log::error("Renderer is not initialized");
            return {};
        }

        GpuMesh resource(data);

        if (!resource.isValid()) {
            return {};
        }

        return m_Meshes.add(std::move(resource));
    }

    TextureHandle Renderer::createTexture(const TextureData& data) {
        if (!m_Initialized) {
            Log::error("Renderer is not initialized");
            return {};
        }

        GpuTexture resource(data);

        if (!resource.isValid()) {
            return {};
        }

        return m_Textures.add(std::move(resource));
    }

    ShaderHandle Renderer::createShader(const std::filesystem::path& vertexFile, const std::filesystem::path& fragmentFile) {
        if (!m_Initialized) {
            Log::error("Renderer is not initialized");
            return {};
        }

        auto resource = ShaderProgram::fromFiles(vertexFile, fragmentFile);

        if (!resource.isValid()) {
            return {};
        }

        return m_Shaders.add(std::move(resource));
    }

    void Renderer::destroy(MeshHandle handle) noexcept {
        m_Meshes.remove(handle);
    }

    void Renderer::destroy(TextureHandle handle) noexcept {
        m_Textures.remove(handle);
    }

    void Renderer::destroy(ShaderHandle handle) noexcept {
        m_Shaders.remove(handle);
    }

    bool Renderer::isAlive(MeshHandle handle) const noexcept {
        return m_Meshes.contains(handle);
    }

    bool Renderer::isAlive(TextureHandle handle) const noexcept {
        return m_Textures.contains(handle);
    }

    bool Renderer::isAlive(ShaderHandle handle) const noexcept {
        return m_Shaders.contains(handle);
    }

    MaterialHandle Renderer::createMaterial(const MaterialDesc& desc) {
        if (!m_Initialized) {
            Log::error("Renderer is not initialized");
            return {};
        }

        if (desc.state.blend != BlendMode::Opaque) {
            Log::error("Only opaque materials are supported");

            return {};
        }

        if (!std::isfinite(desc.params.specularStrength) ||
            desc.params.specularStrength < 0.0f ||
            !std::isfinite(desc.params.shininess) ||
            desc.params.shininess <= 0.0f) {

            Log::error("Invalid material parameters");

            return {};
        }

        Material resource{ desc };

        for (std::size_t i = 0; i < resource.desc.textures.size(); ++i) {

            auto& texture = resource.desc.textures[i];

            if (!texture.valid()) {
                texture = m_DefaultTextures[i];
            }
        }

        if (!materialResourcesAlive(resource.desc)) {
            Log::error("Material references invalid resources");

            return {};
        }

        return m_Materials.add(std::move(resource));
    }

    bool Renderer::createDefaultTextures() {
        TextureData data;

        data.width = 1;
        data.height = 1;

        data.pixels = { 255, 255, 255, 255 };
        data.encoding = TextureEncoding::SRGB;

        const auto whiteColor = createTexture(data);

        if (!whiteColor.valid()) {
            return false;
        }

        data.encoding = TextureEncoding::Linear;

        const auto whiteData = createTexture(data);

        if (!whiteData.valid()) {
            return false;
        }

        data.pixels = { 128, 128, 255, 255 };

        const auto flatNormal = createTexture(data);

        if (!flatNormal.valid()) {
            return false;
        }

        m_DefaultTextures = { whiteColor, flatNormal, whiteData, whiteData, whiteColor };

        return true;
    }

    bool Renderer::materialResourcesAlive(const MaterialDesc& desc) const noexcept {
        if (!m_Shaders.contains(desc.shader)) {
            return false;
        }

        for (const auto texture : desc.textures) {
            if (!m_Textures.contains(texture)) {
                return false;
            }
        }

        return true;
    }

    void Renderer::destroy(MaterialHandle handle) noexcept {
        m_Materials.remove(handle);
    }

    bool Renderer::isAlive(MaterialHandle handle) const noexcept {
        return m_Materials.contains(handle);
    }

    bool Renderer::isMaterialReady(MaterialHandle handle) const noexcept {
        const auto* material = m_Materials.get(handle);

        if (!material) {
            return false;
        }

        return materialResourcesAlive(material->desc);
    }
}