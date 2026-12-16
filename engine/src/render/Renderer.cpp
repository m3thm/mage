#include <mage/render/Renderer.h>
#include <mage/core/Log.h>

#include <utility>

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

        return true;
    }

    void Renderer::shutdown() noexcept {
        if (!m_Initialized) {
            return;
        }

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
}