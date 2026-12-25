#include <mage/render/Renderer.h>
#include <mage/core/Log.h>
#include <mage/render/UniformData.h>
#include <mage/gfx/FrameCommands.h>
#include <mage/core/Frustum.h>
#include <mage/core/Color.h>
#include <algorithm>
#include <limits>
#include <utility>
#include <cmath>
#include <array>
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

        // Authored as display sRGB values; converted once for linear scene rendering.
        const glm::vec3 sceneClearColor = color::srgbToLinear(glm::vec3(0.055f, 0.075f, 0.095f));
        const glm::vec3 sceneAmbientColor = color::srgbToLinear(glm::vec3(0.075f, 0.085f, 0.10f));

        constexpr std::array<TextureEncoding, slotIndex(TextureSlot::Count)> textureSlotEncodings = {
            TextureEncoding::SRGB,   // BaseColor
            TextureEncoding::Linear, // Normal
            TextureEncoding::Linear, // MetallicRoughness
            TextureEncoding::Linear, // Occlusion
            TextureEncoding::SRGB    // Emissive
        };

        mage::LightData packLights(const std::vector<mage::Light>& lights) {
            mage::LightData result{};

            result.countAndReserved[0] = static_cast<std::int32_t>(lights.size());

            // Temporary scene-wide ambient illumination.
            result.ambient = { sceneAmbientColor.x, sceneAmbientColor.y, sceneAmbientColor.z, 0.0f };

            for (std::size_t i = 0; i < lights.size(); ++i) {
                const mage::Light& light = lights[i];

                auto& record = result.lights[i];

                record.position = packVector(glm::vec4(light.position, 1.0f));
                record.rayDirection = packVector(glm::vec4(light.rayDirection, 0.0f));
                record.radiance = packVector(glm::vec4(light.tint * light.strength, 0.0f));
                record.typeAndReserved[0] = static_cast<std::int32_t>(light.type);
                
                if (light.type != mage::LightType::Directional) {
                    record.falloff[0] = light.falloffDistance;
                }

                if (light.type == mage::LightType::Spot) {
                    record.falloff[1] = std::cos(glm::radians(light.innerHalfAngleDegrees));
                    record.falloff[2] = std::cos(glm::radians(light.outerHalfAngleDegrees));
                }
            }

            result.shadowViewProjection = packMatrix(glm::mat4(1.0f));

            return result;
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

    bool Renderer::recreateTargets(int width, int height) {
        m_SceneTarget.release();
        m_ResolveTarget.release();

        if (width <= 0 || height <= 0) {
            return true;
        }

        if (!m_SceneTarget.create({ width, height, m_SampleCount })) {
            Log::error(
                "Failed to create scene framebuffer: ",
                width, " x ", height,
                " at ", m_SampleCount, " samples"
            );
            return false;
        }

        if (m_SampleCount > 1) {
            if (!m_ResolveTarget.create({ width, height, 1 })) {
                Log::error("Failed to create resolve framebuffer: ", width, " x ", height);
                m_SceneTarget.release();
                return false;
            }
        }

        return true;
    }

    bool Renderer::hasValidTargets() const noexcept {
        if (!m_SceneTarget.isValid() ||
            m_SceneTarget.getWidth() != m_Width ||
            m_SceneTarget.getHeight() != m_Height) {
            return false;
        }

        if (!m_SceneTarget.isMultisampled()) {
            return true;
        }

        return m_ResolveTarget.isValid() &&
            m_ResolveTarget.getWidth() == m_Width &&
            m_ResolveTarget.getHeight() == m_Height;
    }

    bool Renderer::init(int sampleCount) {
        if (m_Initialized) {
            Log::error("Renderer is already initialized");
            return false;
        }

        const int maxSampleCount = gfx::Framebuffer::getMaxSampleCount();

        if (sampleCount < 1 || sampleCount > maxSampleCount) {
            Log::error("Unsupported MSAA sample count: ", sampleCount, " (maximum ", maxSampleCount, ")");
            return false;
        }

        Log::info("MSAA sample count: ", sampleCount);

        m_SampleCount = sampleCount;

        m_GlState.invalidate();
        m_GlState.setSeamlessCubemaps(true);
        m_GlState.resetFrameStats();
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

            if (!m_LightUniforms.allocate(sizeof(LightData), UniformUsage::Dynamic)) {
                Log::error("Failed to allocate lighting UBO");

                shutdown();
                return false;
            }

            if (!m_DebugLines.init()) {
                Log::error("Failed to initialize debug line renderer");

                shutdown();
                return false;
            }

            if (!m_Skybox.init()) {
                Log::error("Failed to initialize skybox renderer");

                shutdown();
                return false;
            }

            if (!m_Presentation.init()) {
                Log::error("Failed to initialize presentation renderer");

                shutdown();
                return false;
            }

            if (m_Width > 0 && m_Height > 0) {
                if (!recreateTargets(m_Width, m_Height)) {
                    shutdown();
                    return false;
                }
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
        m_Lights.clear();
        m_SkyboxCubemap = {};
        m_DebugLines.shutdown();
        m_Skybox.shutdown();
        m_Presentation.shutdown();
        m_SceneTarget.release();
        m_ResolveTarget.release();
        m_FrameActive = false;

        m_FrameUniforms.release();
        m_LightUniforms.release();

        m_Width = 0;
        m_Height = 0;
        m_Wireframe = false;
        m_SampleCount = 1;

        m_Materials.clear();

        m_DefaultTextures = {};

        m_Shaders.clear();
        m_Cubemaps.clear();
        m_Textures.clear();
        m_Meshes.clear();

        m_Initialized = false;

        m_OpaqueQueue.clear();

        m_GlState.invalidate();
        m_GlState.resetFrameStats();

        m_Stats = {};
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

    CubemapHandle Renderer::createCubemap(const CubemapData& data) {
        if (!m_Initialized || m_FrameActive) {
            Log::error("Cannot create resources while a frame is active or the renderer is uninitialized");

            return {};
        }

        GpuCubemap resource(data);

        if (!resource.isValid()) {
            return {};
        }

        return m_Cubemaps.add(std::move(resource));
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

        if (resource.hasUniformBlock("LightData")) {
            if (!resource.connectUniformBlock("LightData", LightBinding, sizeof(LightData)) || !resource.hasNormalMatrix()) {
                Log::error("Invalid lighting shader interface");

                return {};
            }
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

    void Renderer::destroy(CubemapHandle handle) noexcept {
        assert(!m_FrameActive);

        if (!m_FrameActive) {
            m_Cubemaps.remove(handle);

            if (m_SkyboxCubemap == handle) {
                m_SkyboxCubemap = {};
            }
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

    std::optional<AABB> Renderer::getMeshBounds(MeshHandle handle) const noexcept {
        const auto* mesh = m_Meshes.get(handle);

        if (!mesh) {
            return std::nullopt;
        }

        return mesh->getBounds();
    }

    bool Renderer::isAlive(TextureHandle handle) const noexcept {
        return m_Textures.contains(handle);
    }

    bool Renderer::isAlive(CubemapHandle handle) const noexcept {
        return m_Cubemaps.contains(handle);
    }

    bool Renderer::isAlive(ShaderHandle handle) const noexcept {
        return m_Shaders.contains(handle);
    }

    MaterialHandle Renderer::createMaterial(const MaterialDesc& desc) {
        if (!m_Initialized || m_FrameActive) {
            Log::error("Cannot create resources while a frame is active or the renderer is uninitialized");

            return {};
        }

        if (desc.state.blend == BlendMode::AlphaTest) {
            Log::error("Alpha-tested materials are not supported yet");

            return {};
        }

        if (desc.state.blend != BlendMode::Opaque && desc.state.blend != BlendMode::AlphaBlend) {
            Log::error("Unsupported material blend mode");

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

        for (std::size_t slot = 0; slot < resource.desc.textures.size(); ++slot) {
            const auto* texture = m_Textures.get(resource.desc.textures[slot]);

            if (!texture || texture->getEncoding() != textureSlotEncodings[slot]) {
                Log::error("Material texture slot ", slot, " has the wrong colour encoding");
                return {};
            }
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

    bool Renderer::buildQueues() {
        m_OpaqueQueue.clear();
        m_TransparentQueue.clear();

        if (m_Items.size() > std::numeric_limits<std::uint32_t>::max()) {
            Log::error("Too many submitted render items");
            return false;
        }

        const auto frustum = Frustum::fromViewProjection(m_View.projection * m_View.view);

        if (!frustum) {
            Log::error("Failed to extract camera frustum");
            return false;
        }

        m_OpaqueQueue.reserve(m_Items.size());
        m_TransparentQueue.reserve(m_Items.size());

        bool canSortOpaque = true;

        for (std::size_t i = 0; i < m_Items.size(); ++i) {
            const RenderItem& item = m_Items[i];
            const auto* mesh = m_Meshes.get(item.mesh);
            const auto* material = m_Materials.get(item.material);

            if (!mesh || !material || !materialResourcesAlive(material->desc)) {
                continue;
            }

            const AABB worldBounds = mesh->getBounds().transformed(item.world);

            if (!worldBounds.isValid()) {
                Log::error("Failed to calculate world-space bounds");
                return false;
            }

            const bool transparent = material->desc.state.blend == BlendMode::AlphaBlend;

            // Preserve submission-order requirements for opaque materials.
            if (!transparent && (!material->desc.state.depthTest || !material->desc.state.depthWrite)) {
                canSortOpaque = false;
            }

            // Only items potentially visible to this camera enter a queue.
            if (!frustum->mayIntersect(worldBounds)) {
                ++m_Stats.frustumCulled;
                continue;
            }

            const glm::vec4 worldCenter(worldBounds.center(), 1.0f);
            const glm::vec4 viewCenter = m_View.view * worldCenter;
            const float viewDepth = -viewCenter.z;

            if (transparent) {
                const auto key = makeTransparentSortKey(item.material, item.mesh, viewDepth);

                if (!key.has_value()) {
                    Log::error("Failed to construct transparent sort key");
                    return false;
                }

                m_TransparentQueue.push_back({ *key, static_cast<std::uint32_t>(i) });
                continue;
            }

            const auto key = makeOpaqueSortKey(material->desc.shader, item.material, item.mesh, viewDepth);

            if (!key.has_value()) {
                Log::error("Failed to construct opaque sort key");
                return false;
            }

            m_OpaqueQueue.push_back({ *key, static_cast<std::uint32_t>(i) });
        }

        const auto byKeyThenSubmission = [](const DrawCommand& a, const DrawCommand& b) {
            if (a.sortKey != b.sortKey) {
                return a.sortKey < b.sortKey;
            }

            return a.itemIndex < b.itemIndex;
            };

        if (canSortOpaque) {
            std::sort(m_OpaqueQueue.begin(), m_OpaqueQueue.end(), byKeyThenSubmission);
        }

        std::sort(m_TransparentQueue.begin(), m_TransparentQueue.end(), byKeyThenSubmission);

        m_Stats.queuedItems = m_OpaqueQueue.size() + m_TransparentQueue.size();

        return true;
    }

    void Renderer::executeQueue(const std::vector<DrawCommand>& queue, QueueKind kind) {
        ShaderHandle currentShader{};
        MaterialHandle currentMaterial{};
        MeshHandle currentMesh{};

        for (const DrawCommand& command : queue) {
            const RenderItem& item = m_Items[command.itemIndex];

            const auto* mesh = m_Meshes.get(item.mesh);
            const auto* material = m_Materials.get(item.material);

            if (!mesh || !material || !materialResourcesAlive(material->desc)) {
                continue;
            }

            const auto* shader = m_Shaders.get(material->desc.shader);

            // Validate per-object transformation data
            // before making resource binding changes.
            const glm::mat3 linearTransform(item.world);

            const float determinant = glm::determinant(linearTransform);
            const bool mirrored = std::isfinite(determinant) && determinant < 0.0f;
            glm::mat3 normalMatrix(1.0f);

            if (shader->hasNormalMatrix()) {
                if (!std::isfinite(determinant) || determinant == 0.0f) {
                    continue;
                }

                normalMatrix = glm::transpose(glm::inverse(linearTransform));

                if (!isFiniteVector(glm::vec4(normalMatrix[0], 0.0f)) || 
                    !isFiniteVector(glm::vec4(normalMatrix[1], 0.0f)) || 
                    !isFiniteVector(glm::vec4(normalMatrix[2], 0.0f))) {
                    continue;
                }
            }

            // Activate a program only when it changes.
            if (material->desc.shader != currentShader) {
                shader->activate();

                currentShader = material->desc.shader;

                ++m_Stats.shaderBinds;
            }

            // Apply the material only when it changes.
            if (item.material != currentMaterial) {
                RenderState state = material->desc.state;

                // The transparent pass never writes depth, so it cannot hide
                // transparent fragments drawn later or geometry behind it.
                if (kind == QueueKind::Transparent) {
                    state.depthWrite = false;
                }

                m_GlState.apply(state);

                material->parameters.bindBase(MaterialBinding);

                for (std::size_t slot = 0;
                    slot < material->desc.textures.size();
                    ++slot) {

                    const auto* texture = m_Textures.get(
                        material->desc.textures[slot]
                    );

                    texture->bindToUnit(
                        static_cast<unsigned int>(slot)
                    );
                }

                currentMaterial = item.material;

                ++m_Stats.materialBinds;
            }

            // Bind geometry only when the mesh changes.
            if (item.mesh != currentMesh) {
                mesh->bind();

                currentMesh = item.mesh;

                ++m_Stats.meshBinds;
            }

            m_GlState.setFrontFaceClockwise(mirrored);
            // Transformation data belongs to this item,
            // even when every resource remains unchanged.
            shader->writeModel(item.world);

            if (shader->hasNormalMatrix()) {
                shader->writeNormalMatrix(normalMatrix);
            }

            for (std::size_t s = 0;
                s < mesh->getSubmeshes().size();
                ++s) {

                mesh->drawBoundSubmesh(s);

                ++m_Stats.drawCalls;
            }

            ++m_Stats.renderedItems;
        }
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
        if (m_FrameActive) {
            assert(!m_FrameActive);
            return;
        }

        if (width == m_Width && height == m_Height) {
            return;
        }

        m_Width = width;
        m_Height = height;

        if (!m_Initialized) {
            return;
        }

        recreateTargets(width, height);
    }

    void Renderer::setWireframe(bool enabled) noexcept {
        m_Wireframe = enabled;
    }

    bool Renderer::setSkybox(CubemapHandle cubemap) {
        if (!m_Initialized) {
            Log::error("Cannot set skybox before renderer initialization");

            return false;
        }

        if (!cubemap.valid()) {
            m_SkyboxCubemap = {};

            return true;
        }

        if (!isAlive(cubemap)) {
            Log::error("Cannot set skybox to an invalid cubemap");

            return false;
        }

        m_SkyboxCubemap = cubemap;

        return true;
    }

    bool Renderer::beginFrame(const RenderView& view) {
        if (!m_Initialized || m_FrameActive || m_Width <= 0 || m_Height <= 0 || !hasValidTargets()) {
            return false;
        }

        if (!std::isfinite(view.exposure) || view.exposure < 0.0f) {
            Log::error("RenderView exposure must be finite and non-negative");
            return false;
        }

        m_View = view;
        m_Stats = {};
        m_GlState.resetFrameStats();
        m_Items.clear();
        m_Lights.clear();
        m_OpaqueQueue.clear();
        m_DebugLines.clear();
        m_FrameActive = true;

        return true;
    }

    bool Renderer::submitLight(const Light& light) {
        if (!m_FrameActive || m_Lights.size() >= MaxLights) {
            return false;
        }

        switch (light.type) {
        case LightType::Directional:
        case LightType::Point:
        case LightType::Spot:
            break;
        default:
            return false;
        }

        // Validate shared properties.
        if (!isFiniteVector(glm::vec4(light.position, 1.0f)) ||
            !isFiniteVector(glm::vec4(light.rayDirection, 0.0f)) ||
            !isFiniteVector(glm::vec4(light.tint, 0.0f)) ||
            !std::isfinite(light.strength) ||
            light.strength < 0.0f || glm::any(glm::lessThan(light.tint, glm::vec3(0.0f)))) {
            return false;
        }

        const glm::vec3 radiance = light.tint * light.strength;

        if (!isFiniteVector(glm::vec4(radiance, 0.0f))) {
            return false;
        }

        // Point and spot lights require distance attenuation.
        if (light.type != LightType::Directional) {
            if (!std::isfinite(light.falloffDistance) || light.falloffDistance <= 0.0f) {
                return false;
            }
        }

        // Spotlights require two ordered cone angles.
        if (light.type == LightType::Spot) {
            const float inner = light.innerHalfAngleDegrees;
            const float outer = light.outerHalfAngleDegrees;

            if (!std::isfinite(inner) || !std::isfinite(outer) || inner < 0.0f || outer <= inner || outer >= 90.0f) {
                return false;
            }

            const float innerCos = std::cos(glm::radians(inner));
            const float outerCos = std::cos(glm::radians(outer));

            if (!(innerCos > outerCos)) {
                return false;
            }
        }

        Light normalized = light;

        // Only directional and spot lights require a direction.
        if (light.type != LightType::Point) {
            const float lengthSquared = glm::dot(light.rayDirection, light.rayDirection);

            if (!std::isfinite(lengthSquared) || lengthSquared <= 0.0f) {
                return false;
            }

            normalized.rayDirection = light.rayDirection / std::sqrt(lengthSquared);
        }
        else {
            normalized.rayDirection = glm::vec3(0.0f);
        }

        m_Lights.push_back(normalized);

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

        ++m_Stats.submittedItems;

        return true;
    }

    bool Renderer::submitDebugLine(const glm::vec3& from, const glm::vec3& to, const glm::vec3& color) {
        if (!m_FrameActive) {
            return false;
        }

        return m_DebugLines.addLine(from, to, color);
    }

    bool Renderer::submitDebugBox(const AABB& bounds, const glm::vec3& color) {
        if (!m_FrameActive) {
            return false;
        }

        return m_DebugLines.addBox(bounds, color);
    }

    bool Renderer::endFrame() {
        if (!m_FrameActive) {
            return false;
        }

        if (!buildQueues()) {
            m_OpaqueQueue.clear();
            m_Items.clear();
            m_Lights.clear();
            m_DebugLines.clear();
            m_FrameActive = false;

            return false;
        }

        const FrameData frame = packFrame(m_View);
        const LightData lighting = packLights(m_Lights);

        if (!m_FrameUniforms.upload(&frame, sizeof(frame)) || !m_LightUniforms.upload(&lighting, sizeof(lighting))) {
            Log::error("Failed to upload frame uniform data");

            m_Items.clear();
            m_Lights.clear();
            m_OpaqueQueue.clear();
            m_DebugLines.clear();
            m_FrameActive = false;

            return false;
        }

        m_FrameUniforms.bindBase(FrameBinding);
        m_LightUniforms.bindBase(LightBinding);

        m_SceneTarget.bind();

        gfx::clearFrame(
            m_GlState,
            m_SceneTarget.getWidth(),
            m_SceneTarget.getHeight(),
            sceneClearColor.x,
            sceneClearColor.y,
            sceneClearColor.z,
            1.0f
        );

        m_GlState.setWireframe(m_Wireframe);

        executeQueue(m_OpaqueQueue, QueueKind::Opaque);

        if (const auto* skybox = m_Cubemaps.get(m_SkyboxCubemap); skybox != nullptr) {
            RenderState skyboxState;
            skyboxState.depthTest = true;
            skyboxState.depthWrite = false;
            skyboxState.depthFunction = DepthFunction::LessEqual;
            skyboxState.cull = CullMode::Back;
            skyboxState.blend = BlendMode::Opaque;

            m_GlState.setWireframe(false);
            m_GlState.setFrontFaceClockwise(false);
            m_GlState.apply(skyboxState);

            const glm::mat4 rotationOnlyView(glm::mat3(m_View.view));
            const glm::mat4 skyboxViewProjection = m_View.projection * rotationOnlyView;

            m_Skybox.draw(*skybox, skyboxViewProjection);

            ++m_Stats.drawCalls;
            ++m_Stats.shaderBinds;
        }

        if (!m_TransparentQueue.empty()) {
            executeQueue(m_TransparentQueue, QueueKind::Transparent);
        }

        const gfx::Framebuffer* presentationSource = &m_SceneTarget;

        if (m_SceneTarget.isMultisampled()) {
            if (!m_SceneTarget.resolveColorTo(m_ResolveTarget)) {
                Log::error("Failed to resolve MSAA scene target");

                m_Items.clear();
                m_Lights.clear();
                m_OpaqueQueue.clear();
                m_DebugLines.clear();
                m_FrameActive = false;

                return false;
            }

            presentationSource = &m_ResolveTarget;
        }

        RenderState presentationState;
        presentationState.depthTest = false;
        presentationState.depthWrite = false;
        presentationState.cull = CullMode::None;
        presentationState.blend = BlendMode::Opaque;

        m_GlState.setWireframe(false);
        m_GlState.apply(presentationState);

        gfx::Framebuffer::bindDefault();
        gfx::setViewport(m_Width, m_Height);

        m_Presentation.draw(*presentationSource, m_View.exposure);

        ++m_Stats.drawCalls;
        ++m_Stats.shaderBinds;

        if (!m_DebugLines.isEmpty()) {
            RenderState debugState;
            debugState.depthTest = false;
            debugState.depthWrite = false;
            debugState.cull = CullMode::None;
            debugState.blend = BlendMode::Opaque;

            m_GlState.apply(debugState);

            m_DebugLines.draw(m_View.projection * m_View.view);

            ++m_Stats.drawCalls;
            ++m_Stats.shaderBinds;
        }

        m_Stats.skippedItems = m_Stats.submittedItems - m_Stats.frustumCulled - m_Stats.renderedItems;

        m_Stats.stateChanges = m_GlState.getChangeCount();

        ShaderProgram::deactivate();

        m_Items.clear();
        m_Lights.clear();
        m_OpaqueQueue.clear();
        m_DebugLines.clear();

        m_FrameActive = false;

        return true;
    }
}