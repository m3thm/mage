#include <mage/render/Renderer.h>
#include <mage/core/Log.h>
#include <mage/render/UniformData.h>
#include <mage/gfx/FrameCommands.h>

#include <utility>
#include <cmath>
#include <cassert>

namespace mage {

    namespace {
        mage::Matrix4Data packMatrix(const glm::mat4& matrix) {
            mage::Matrix4Data packed{};

            for (int column = 0; column < 4; ++column) {
                for (int row = 0; row < 4; ++row) {
                    packed[static_cast<std::size_t>(
                        column * 4 + row
                        )] = matrix[column][row];
                }
            }

            return packed;
        }

        mage::Float4 packVector(const glm::vec4& value) {
            return { value.x, value.y, value.z, value.w };
        }

        mage::FrameData packFrame(const mage::RenderView& view) {
            return {
                packMatrix(view.view),
                packMatrix(view.projection),
                packMatrix(view.projection * view.view),

                {
                    view.position.x,
                    view.position.y,
                    view.position.z,
                    view.timeSeconds
                },

                {
                    view.nearPlane,
                    view.farPlane,
                    view.exposure,
                    0.0f
                }
            };
        }

        mage::MaterialData packMaterial(const mage::MaterialParams& params) {
            return {
                packVector(params.baseColor),
                packVector(params.emissive),

                {
                    params.specularStrength,
                    params.shininess,
                    0.0f,
                    0.0f
                }
            };
        }

        bool isFiniteVector(const glm::vec4& value) noexcept {
            return std::isfinite(value.x) &&
                std::isfinite(value.y) &&
                std::isfinite(value.z) &&
                std::isfinite(value.w);
        }
    }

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

            if (!m_FrameUniforms.allocate(sizeof(FrameData), UniformUsage::Dynamic)) {
                Log::error("Failed to allocate frame UBO");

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

        m_Items.clear();
        m_FrameActive = false;

        m_FrameUniforms.release();

        m_Width = 0;
        m_Height = 0;
        m_Wireframe = false;

        m_Materials.clear();

        m_DefaultTextures = {};

        m_Shaders.clear();
        m_Textures.clear();
        m_Meshes.clear();

        m_Initialized = false;
    }
    
    MeshHandle Renderer::createMesh(const MeshData& data) {
        if (!m_Initialized || m_FrameActive) {
            Log::error("Cannot create resources while a frame is active or the renderer is uninitialized");

            return {};
        }

        GpuMesh resource(data);

        if (!resource.isValid()) {
            return {};
        }

        return m_Meshes.add(std::move(resource));
    }

    TextureHandle Renderer::createTexture(const TextureData& data) {
        if (!m_Initialized || m_FrameActive) {
            Log::error("Cannot create resources while a frame is active or the renderer is uninitialized");

            return {};
        }

        GpuTexture resource(data);

        if (!resource.isValid()) {
            return {};
        }

        return m_Textures.add(std::move(resource));
    }

    ShaderHandle Renderer::createShader(const std::filesystem::path& vertexFile, const std::filesystem::path& fragmentFile) {
        if (!m_Initialized || m_FrameActive) {
            Log::error("Cannot create resources while a frame is active or the renderer is uninitialized");

            return {};
        }

        auto resource = ShaderProgram::fromFiles(vertexFile, fragmentFile);

        if (!resource.isValid()) {
            return {};
        }

        if (!resource.connectUniformBlock("FrameData", FrameBinding, sizeof(FrameData)) ||
            !resource.connectUniformBlock("MaterialData", MaterialBinding, sizeof(MaterialData)) ||
            !resource.hasModelMatrix()) {
            Log::error("Shader does not satisfy renderer interface");
            return {};
        }

        resource.activate();
        resource.write("uBaseColorMap", static_cast<int>(slotIndex(TextureSlot::BaseColor)));
        ShaderProgram::deactivate();

        return m_Shaders.add(std::move(resource));
    }

    void Renderer::destroy(MeshHandle handle) noexcept {
        assert(!m_FrameActive);

        if (!m_FrameActive) {
            m_Meshes.remove(handle);
        }
    }

    void Renderer::destroy(TextureHandle handle) noexcept {
        assert(!m_FrameActive);

        if (!m_FrameActive) {
            m_Textures.remove(handle);
        }
    }

    void Renderer::destroy(ShaderHandle handle) noexcept {
        assert(!m_FrameActive);

        if (!m_FrameActive) {
            m_Shaders.remove(handle);
        }
    }

    void Renderer::destroy(MaterialHandle handle) noexcept {
        assert(!m_FrameActive);

        if (!m_FrameActive) {
            m_Materials.remove(handle);
        }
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
        if (!m_Initialized || m_FrameActive) {
            Log::error("Cannot create resources while a frame is active or the renderer is uninitialized");

            return {};
        }

        if (desc.state.blend != BlendMode::Opaque) {
            Log::error("Only opaque materials are supported");

            return {};
        }

        if (!isFiniteVector(desc.params.baseColor) ||
            !isFiniteVector(desc.params.emissive) ||
            !std::isfinite(desc.params.specularStrength) ||
            desc.params.specularStrength < 0.0f ||
            !std::isfinite(desc.params.shininess) ||
            desc.params.shininess <= 0.0f) {

            Log::error("Invalid material parameters");

            return {};
        }

        Material resource{ desc,{} };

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

        const MaterialData packed = packMaterial(resource.desc.params);

        if (!resource.parameters.allocate(sizeof(packed), UniformUsage::Static, &packed)) {
            Log::error("Failed to allocate material UBO");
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

    void Renderer::onResize(int width, int height) {
        m_Width = width;
        m_Height = height;
    }

    void Renderer::setWireframe(bool enabled) noexcept {
        m_Wireframe = enabled;
    }

    bool Renderer::beginFrame(const RenderView& view) {
        if (!m_Initialized || m_FrameActive || m_Width <= 0 || m_Height <= 0) {
            return false;
        }

        m_View = view;
        m_Items.clear();
        m_FrameActive = true;

        return true;
    }

    bool Renderer::submit(const RenderItem& item) {
        if (!m_FrameActive) {
            return false;
        }

        if (!isAlive(item.mesh) || !isMaterialReady(item.material)) {
            return false;
        }

        m_Items.push_back(item);

        return true;
    }

    bool Renderer::endFrame() {
        if (!m_FrameActive) {
            return false;
        }

        const FrameData frame = packFrame(m_View);

        if (!m_FrameUniforms.upload(&frame, sizeof(frame))) {
            Log::error("Frame UBO upload failed");

            m_Items.clear();
            m_FrameActive = false;

            return false;
        }

        m_FrameUniforms.bindBase(FrameBinding);

        gfx::clearFrame(m_Width, m_Height, 0.055f, 0.075f, 0.095f, 1.0f);

        gfx::setWireframe(m_Wireframe);

        for (const RenderItem& item : m_Items) {
            const auto* mesh = m_Meshes.get(item.mesh);
            const auto* material = m_Materials.get(item.material);

            if (!mesh || !material || !materialResourcesAlive(material->desc)) {
                continue;
            }

            const auto* shader = m_Shaders.get(material->desc.shader);

            gfx::applyRenderState(material->desc.state);

            shader->activate();

            material->parameters.bindBase(MaterialBinding);

            for (std::size_t slot = 0; slot < material->desc.textures.size(); ++slot) {
                const auto* texture = m_Textures.get(material->desc.textures[slot]);

                texture->bindToUnit(static_cast<unsigned int>(slot));
            }

            shader->writeModel(item.world);

            for (std::size_t s = 0; s < mesh->getSubmeshes().size(); ++s) {
                mesh->drawSubmesh(s);
            }
        }

        ShaderProgram::deactivate();

        m_Items.clear();
        m_FrameActive = false;

        return true;
    }
}