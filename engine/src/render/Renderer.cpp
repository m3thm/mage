#include <mage/render/Renderer.h>
#include <mage/core/Log.h>
#include <mage/render/ModelMaterial.h>
#include <mage/render/UniformData.h>
#include <mage/core/Frustum.h>
#include <mage/core/Color.h>
#include <mage/core/MaskMips.h>
#include <mage/gfx/EnvironmentBaker.h>

#include "RenderPass.h"
#include "RenderPasses.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <limits>
#include <map>
#include <tuple>
#include <memory>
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
                { params.emissive.r, params.emissive.g, params.emissive.b,
                  params.occlusionStrength },
                { params.metallic, params.roughness, params.alphaCutoff,
                  params.normalScale }
            };
        }

        constexpr float directionalShadowHalfExtent = 12.0f;
        constexpr float directionalShadowDistance = 32.0f;
        constexpr float directionalShadowNear = 1.0f;
        constexpr float directionalShadowFar = 64.0f;

        constexpr const char* shadowVertexSource = R"GLSL(
#version 330 core

layout(location = 0) in vec3 vertexPosition;
#ifdef ALPHA_TEST
layout(location = 2) in vec2 vertexUV;
out vec2 maskUV;
#endif

const int MaxLights = 8;

struct LightRecord {
    vec4 position;
    vec4 rayDirection;
    vec4 radiance;
    ivec4 typeAndReserved;

    vec4 falloff;
};

layout(std140) uniform LightData {
    ivec4 countAndReserved;
    vec4 ambient;
    LightRecord lights[MaxLights];
    mat4 shadowViewProjection;
    vec4 shadowParameters;
} lighting;

uniform mat4 uModel;

void main() {
#ifdef ALPHA_TEST
    maskUV = vertexUV;
#endif
    gl_Position = lighting.shadowViewProjection * uModel * vec4(vertexPosition, 1.0);
}
)GLSL";

        constexpr const char* shadowFragmentSource = R"GLSL(
#version 330 core

#ifdef ALPHA_TEST
in vec2 maskUV;
uniform sampler2D uBaseColorMap;
uniform float uAlphaFactor;
uniform float uAlphaCutoff;
#endif
out vec4 fragmentColor;

void main() {
#ifdef ALPHA_TEST
    if (texture(uBaseColorMap, maskUV).a * uAlphaFactor < uAlphaCutoff) {
        discard;
    }
#endif
    fragmentColor = vec4(1.0);
}
)GLSL";

        std::string withFeatures(std::string source, bool normalMapped, bool alphaTested) {
            const auto first = source.find_first_not_of(" \r\n\t");
            const auto end = source.find('\n', first);
            if (end == std::string::npos || source.compare(first, 8, "#version") != 0) {
                Log::error("Shader variants require a leading #version line");
                return {};
            }
            if (normalMapped) {
                source.insert(end + 1, "#define HAS_NORMAL_MAP 1\n");
            }
            if (alphaTested) {
                source.insert(end + 1, "#define ALPHA_TEST 1\n");
            }
            return source;
        }

        // Authored as display sRGB values; converted once for linear scene rendering.
        const glm::vec3 sceneAmbientColor = color::srgbToLinear(glm::vec3(0.075f, 0.085f, 0.10f));

        constexpr std::array<TextureEncoding, slotIndex(TextureSlot::Count)> textureSlotEncodings = {
            TextureEncoding::SRGB,   // BaseColor
            TextureEncoding::Linear, // Normal
            TextureEncoding::Linear, // MetallicRoughness
            TextureEncoding::Linear, // Occlusion
            TextureEncoding::SRGB    // Emissive
        };

        mage::LightData packLights(
            const std::vector<mage::Light>& lights,
            int shadowLightIndex,
            const glm::mat4& shadowViewProjection,
            const mage::ShadowSettings& shadowSettings) {
            mage::LightData result{};

            result.countAndReserved[0] = static_cast<std::int32_t>(lights.size());
            result.countAndReserved[1] = shadowLightIndex;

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

            result.shadowViewProjection = packMatrix(shadowViewProjection);
            result.shadowParameters = {
                shadowSettings.depthBias,
                shadowSettings.normalBias,
                0.0f,
                0.0f
            };

            return result;
        }

        bool isFiniteVector(const glm::vec4& value) noexcept {
            return std::isfinite(value.x) &&
                std::isfinite(value.y) &&
                std::isfinite(value.z) &&
                std::isfinite(value.w);
        }

        bool isFiniteAffineTransform(const glm::mat4 & matrix) noexcept {
            for (int column = 0; column < 4; ++column) {
                for (int row = 0; row < 4; ++row) {
                    if (!std::isfinite(matrix[column][row])) {
                        return false;
                        
                    }
                    
                }
                
            }
            
            return matrix[0][3] == 0.0f &&
                matrix[1][3] == 0.0f &&
                matrix[2][3] == 0.0f &&
                matrix[3][3] == 1.0f;
        }

        template <typename Function>
        class ScopeExit {
        public:
            explicit ScopeExit(Function function)
                : m_Function(std::move(function)) {}

            ~ScopeExit() {
                if (m_Active) {
                    m_Function();
                }
            }

            ScopeExit(const ScopeExit&) = delete;
            ScopeExit& operator=(const ScopeExit&) = delete;

            void dismiss() noexcept {
                m_Active = false;
            }

        private:
            Function m_Function;
            bool m_Active = true;
        };

        template <typename Function>
        ScopeExit<Function> makeScopeExit(Function function) {
            return ScopeExit<Function>(std::move(function));
        }
    }

    Renderer::Renderer() = default;

    Renderer::~Renderer() {
        shutdown();
    }

    bool Renderer::recreateTargets(int width, int height) {
        for (const auto& pass : m_Passes) {
            if (!pass->resize(width, height)) {
                Log::error("Failed to resize render pass targets");

                for (const auto& ownedPass : m_Passes) {
                    ownedPass->releaseTargets();
                }

                return false;
            }
        }

        return true;
    }

    bool Renderer::hasValidTargets() const noexcept {
        for (const auto& pass : m_Passes) {
            if (!pass->hasValidTargets(m_Width, m_Height)) {
                return false;
            }
        }

        return true;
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

            m_BrdfLut = gfx::EnvironmentBaker::integrateBrdf(m_GlState);
            if (!m_BrdfLut.isValid()) {
                Log::error("Failed to create the BRDF integration LUT");
                shutdown();
                return false;
            }
            Log::info("BRDF LUT ready: 512 x 512 RG16F");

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

            m_ShadowShader = ShaderProgram::fromSources(shadowVertexSource, shadowFragmentSource);

            if (!m_ShadowShader.isValid() ||
                !m_ShadowShader.connectUniformBlock("LightData", LightBinding, sizeof(LightData)) ||
                !m_ShadowShader.hasModelMatrix()) {
                Log::error("Failed to initialize shadow depth shader");

                shutdown();
                return false;
            }

            m_Passes.push_back(std::make_unique<ShadowPass>());
            m_ShadowPass = static_cast<ShadowPass*>(m_Passes.back().get());

            m_Passes.push_back(std::make_unique<OpaquePass>(m_SampleCount));
            m_OpaquePass = static_cast<OpaquePass*>(m_Passes.back().get());

            m_Passes.push_back(std::make_unique<SkyboxPass>());
            m_Passes.push_back(std::make_unique<TransparentPass>());
            m_Passes.push_back(std::make_unique<PresentationPass>(m_SampleCount));
            m_Passes.push_back(std::make_unique<DebugOverlayPass>(m_DebugLines));

            for (const auto& pass : m_Passes) {
                if (!pass->init()) {
                    shutdown();
                    return false;
                }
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
        m_OpaqueQueue.clear();
        m_TransparentQueue.clear();
        m_SkyboxCubemap = {};
        m_FrameActive = false;

        for (const auto& pass : m_Passes) {
            pass->shutdown();
            pass->releaseTargets();
        }

        m_Passes.clear();
        m_ShadowPass = nullptr;
        m_OpaquePass = nullptr;

        m_DebugLines.shutdown();
        m_ShadowShader = ShaderProgram{};
        m_MaskedShadowShader = ShaderProgram{};

        m_ShadowLightIndex = -1;
        m_ShadowViewProjection = glm::mat4(1.0f);
        m_ShadowSettings = {};

        m_FrameUniforms.release();
        m_LightUniforms.release();

        m_Width = 0;
        m_Height = 0;
        m_Wireframe = false;
        m_SampleCount = 1;

        m_Models.clear();
        m_Materials.clear();

        m_DefaultTextures = {};

        m_ShaderFamilies.clear();
        m_Shaders.clear();
        m_BrdfLut = GpuTexture{};
        m_Cubemaps.clear();
        m_Textures.clear();
        m_Meshes.clear();

        m_Initialized = false;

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

    CubemapHandle Renderer::createHdrCubemap(const HdrImageData& image, int faceSize) {
        if (!m_Initialized || m_FrameActive) {
            Log::error("Create HDR cubemaps between frames after renderer initialization");
            return {};
        }

        auto resource = gfx::EnvironmentBaker::capture(image, faceSize, m_GlState);
        if (!resource.isValid()) return {};
        return m_Cubemaps.add(std::move(resource));
    }

    CubemapHandle Renderer::createIrradianceCubemap(CubemapHandle source) {
        if (!m_Initialized || m_FrameActive) {
            Log::error("Bake irradiance between frames after renderer initialization");
            return {};
        }
        const auto* input = m_Cubemaps.get(source);
        if (!input) {
            Log::error("Invalid source cubemap for diffuse IBL");
            return {};
        }
        auto result = gfx::EnvironmentBaker::irradiance(*input, m_GlState);
        if (!result.isValid()) return {};
        return m_Cubemaps.add(std::move(result));
    }

    CubemapHandle Renderer::createPrefilteredCubemap(CubemapHandle source) {
        if (!m_Initialized || m_FrameActive) {
            Log::error("Bake specular IBL between frames after renderer initialization");
            return {};
        }

        const auto* input = m_Cubemaps.get(source);
        if (!input) {
            Log::error("Invalid source cubemap for specular IBL");
            return {};
        }

        auto result = gfx::EnvironmentBaker::prefilter(*input, m_GlState);
        if (!result.isValid()) return {};
        return m_Cubemaps.add(std::move(result));
    }

    ShaderHandle Renderer::createShader(const std::filesystem::path& vertexFile, const std::filesystem::path& fragmentFile) {
        if (!m_Initialized || m_FrameActive) {
            Log::error("Cannot create resources while a frame is active or the renderer is uninitialized");

            return {};
        }

        auto sources = ShaderSources::load(vertexFile, fragmentFile);
        const auto shader = buildShader(sources, false);
        if (shader.valid()) {
            auto rollback = makeScopeExit([&]() noexcept { m_Shaders.remove(shader); });
            m_ShaderFamilies.emplace(shader.index, ShaderFamily{ std::move(sources), {} });
            rollback.dismiss();
        }
        return shader;
    }

    ShaderHandle Renderer::buildShader(const ShaderSources& sources, bool normalMapped, bool alphaTested) {
        auto resource = normalMapped || alphaTested
            ? ShaderProgram::fromSources(withFeatures(sources.vertex, normalMapped, alphaTested),
                withFeatures(sources.fragment, normalMapped, alphaTested))
            : ShaderProgram::fromSources(sources.vertex, sources.fragment);

        if (!resource.isValid()) {
            return {};
        }

        if (!resource.connectUniformBlock("FrameData", FrameBinding, sizeof(FrameData)) ||
            !resource.connectUniformBlock("MaterialData", MaterialBinding, sizeof(MaterialData)) ||
            !resource.hasModelMatrix()) {
            Log::error("Shader does not satisfy renderer interface");
            return {};
        }

        const bool usesLighting = resource.hasUniformBlock("LightData");

        if (usesLighting) {
            if (!resource.connectUniformBlock("LightData", LightBinding, sizeof(LightData)) || !resource.hasNormalMatrix()) {
                Log::error("Invalid lighting shader interface");

                return {};
            }
        }

        resource.activate();
        resource.write("uBaseColorMap", static_cast<int>(slotIndex(TextureSlot::BaseColor)));

        resource.write("uEmissiveMap", static_cast<int>(slotIndex(TextureSlot::Emissive)));
        if (usesLighting) {
            if (normalMapped) {
                resource.write("uNormalMap", static_cast<int>(slotIndex(TextureSlot::Normal)));
            }
            resource.write("uMetallicRoughnessMap", static_cast<int>(slotIndex(TextureSlot::MetallicRoughness)));
            resource.write("uOcclusionMap", static_cast<int>(slotIndex(TextureSlot::Occlusion)));
            resource.write("uShadowMap", static_cast<int>(ShadowMapTextureUnit));
            resource.write("uIrradianceMap", static_cast<int>(IrradianceTextureUnit));
            resource.write("uPrefilterMap", static_cast<int>(PrefilterTextureUnit));
            resource.write("uBrdfLut", static_cast<int>(BrdfLutTextureUnit));
        }

        ShaderProgram::deactivate();

        return m_Shaders.add(std::move(resource));
    }

    void Renderer::destroy(MeshHandle handle) noexcept {
        assert(!m_FrameActive);

        if (!m_FrameActive) {
            m_Meshes.remove(handle);
        }
    }

    void Renderer::destroy(ModelHandle handle) noexcept {
        assert(!m_FrameActive);

        if (m_FrameActive) {
            return;
        }

        const auto* model = m_Models.get(handle);

        if (!model) {
            return;
        }

        for (const auto mesh : model->ownedMeshes) {
            m_Meshes.remove(mesh);
        }

        for (const auto material : model->ownedMaterials) {
            m_Materials.remove(material);
        }

        for (const auto texture : model->ownedTextures) {
            m_Textures.remove(texture);
        }

        m_Models.remove(handle);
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

        if (!m_FrameActive && m_Shaders.contains(handle)) {
            const auto family = m_ShaderFamilies.find(handle.index);
            if (family != m_ShaderFamilies.end()) {
                for (const auto variant : family->second.variants) {
                    m_Shaders.remove(variant);
                }
                m_ShaderFamilies.erase(family);
            }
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

    bool Renderer::isAlive(ModelHandle handle) const noexcept {
        return m_Models.contains(handle);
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

        const bool masked = desc.state.blend == BlendMode::AlphaTest;
        if (masked && (!desc.state.depthTest || !desc.state.depthWrite ||
            !std::isfinite(desc.params.alphaCutoff) || desc.params.alphaCutoff < 0.0f)) {
            Log::error("Cutouts require depth testing, depth writes and a valid cutoff");
            return {};
        }
        if (!masked && desc.state.blend != BlendMode::Opaque && desc.state.blend != BlendMode::AlphaBlend) {
            Log::error("Unsupported material blend mode");

            return {};
        }

        if (!isFiniteVector(desc.params.baseColor) ||
            !isFiniteVector(desc.params.emissive) ||
            !std::isfinite(desc.params.normalScale) ||
            !std::isfinite(desc.params.occlusionStrength) ||
            desc.params.occlusionStrength < 0.0f || desc.params.occlusionStrength > 1.0f ||
            !std::isfinite(desc.params.metallic) ||
            desc.params.metallic < 0.0f || desc.params.metallic > 1.0f ||
            !std::isfinite(desc.params.roughness) ||
            desc.params.roughness < 0.0f || desc.params.roughness > 1.0f) {
            Log::error("Invalid material parameters");
            return {};
        }

        if (!std::isfinite(desc.state.polygonOffsetFactor) || !std::isfinite(desc.state.polygonOffsetUnits)) {
            Log::error("Invalid material polygon offset");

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

        const auto normalSlot = slotIndex(TextureSlot::Normal);
        const bool mapped = resource.desc.textures[normalSlot] != m_DefaultTextures[normalSlot] &&
            m_Shaders.get(desc.shader)->hasNormalMatrix();
        if (masked && !m_MaskedShadowShader.isValid()) {
            auto program = ShaderProgram::fromSources(withFeatures(shadowVertexSource, false, true),
                withFeatures(shadowFragmentSource, false, true));
            if (!program.isValid() || !program.hasModelMatrix() ||
                !program.connectUniformBlock("LightData", LightBinding, sizeof(LightData))) {
                Log::error("Failed to initialize cutout shadow shader");
                return {};
            }
            program.activate();
            program.write("uBaseColorMap", static_cast<int>(slotIndex(TextureSlot::BaseColor)));
            ShaderProgram::deactivate();
            m_MaskedShadowShader = std::move(program);
        }
        if (mapped || masked) {
            auto& family = m_ShaderFamilies.at(desc.shader.index);
            auto& variant = family.variants[(mapped ? 1u : 0u) | (masked ? 2u : 0u)];
            if (!m_Shaders.contains(variant)) {
                variant = buildShader(family.sources, mapped, masked);
                if (!variant.valid()) {
                    return {};
                }
            }
            resource.desc.shader = variant;
        }

        const MaterialData packed = packMaterial(resource.desc.params);

        if (!resource.parameters.allocate(sizeof(packed), UniformUsage::Static, &packed)) {
            Log::error("Failed to allocate material UBO");
            return {};
        }

        return m_Materials.add(std::move(resource));
    }

    ModelHandle Renderer::createModel(const ModelData& data, ShaderHandle shader) {
        if (!m_Initialized || m_FrameActive) {
            Log::error("Cannot create resources while a frame is active or the renderer is uninitialized");
            return {};
        }

        if (!isAlive(shader)) {
            Log::error("Cannot create model with an invalid shader");
            return {};
        }

        std::vector<MaterialDesc> materialDescs;
        materialDescs.reserve(data.materials.size());

        for (std::size_t i = 0; i < data.materials.size(); ++i) {
            const auto desc = makeModelMaterialDesc(data.materials[i], shader);

            if (!desc.has_value()) {
                Log::error("Invalid material ", i, " in model");
                return {};
            }

            materialDescs.push_back(*desc);
        }

        const auto defaultMaterialDesc = makeModelMaterialDesc(ModelMaterial{}, shader);

        if (!defaultMaterialDesc.has_value()) {
            Log::error("Invalid default model material");
            return {};
        }

        for (std::size_t nodeIndex = 0; nodeIndex < data.nodes.size(); ++nodeIndex) {
            const auto& node = data.nodes[nodeIndex];

            if (node.mesh >= data.meshes.size()) {
                Log::error("Model node ", nodeIndex, " references an invalid mesh");
                return {};
            }

            if (!isFiniteAffineTransform(node.world)) {
                Log::error("Model node ", nodeIndex, " has an invalid transform");
                return {};
            }
        }

        for (std::size_t meshIndex = 0; meshIndex < data.meshes.size(); ++meshIndex) {
            for (const auto& primitive : data.meshes[meshIndex].primitives) {
                if (primitive.material.has_value() &&
                    *primitive.material >= data.materials.size()) {
                    Log::error("Model mesh ", meshIndex, " references an invalid material");
                    return {};
                }
            }
        }

        ModelResource model;

        model.ownedMaterials.reserve(data.materials.size() + 1);
        model.nodes.reserve(data.nodes.size());
        model.meshes.resize(data.meshes.size());

        std::size_t primitiveCapacity = 0;

        for (const auto& mesh : data.meshes) {
            primitiveCapacity += mesh.primitives.size();
        }

        model.ownedMeshes.reserve(primitiveCapacity);

        auto cleanup = makeScopeExit([this, &model]() noexcept {
            for (const auto mesh : model.ownedMeshes) {
                m_Meshes.remove(mesh);
            }

            for (const auto material : model.ownedMaterials) {
                m_Materials.remove(material);
            }
            for (const auto texture : model.ownedTextures) {
                m_Textures.remove(texture);
            }
        });

        // Sampling state belongs to the GL texture. Never alias different
        // encodings or sampler settings, even for the same source image.
        using Key = std::tuple<std::size_t, TextureEncoding, ModelWrap, ModelWrap, ModelFilter, ModelFilter, int>;
        std::map<Key, TextureHandle> uploads;
        auto resolve = [&](const ModelTextureRef& ref, std::size_t slot, int threshold) -> TextureHandle {
            if (ref.texture >= data.textures.size() || ref.encoding != textureSlotEncodings[slot] ||
                ref.texCoord != 0) {
                Log::error("Invalid model texture reference or unsupported UV set at slot ", slot);
                return {};
            }
            const auto& texture = data.textures[ref.texture];
            if (texture.image >= data.images.size()) {
                Log::error("Missing model image at slot ", slot);
                return {};
            }
            const auto& sampler = texture.sampler;
            const Key key{ texture.image, ref.encoding, sampler.wrapS, sampler.wrapT,
                sampler.minFilter, sampler.magFilter, threshold };
            auto entry = uploads.try_emplace(key);
            if (entry.second) {
                GpuTexture gpu(data.images[texture.image], ref.encoding, sampler, threshold);
                if (!gpu.isValid()) {
                    return {};
                }
                // Allocate ownership storage before transferring into the pool.
                model.ownedTextures.emplace_back();
                const auto handle = m_Textures.add(std::move(gpu));
                model.ownedTextures.back() = handle;
                entry.first->second = handle;
            }
            return entry.first->second;
        };

        std::vector<MaterialHandle> materialHandles(data.materials.size());

        for (std::size_t i = 0; i < data.materials.size(); ++i) {
            const auto& source = data.materials[i];
            const std::array<const std::optional<ModelTextureRef>*, slotIndex(TextureSlot::Count)> refs{
                &source.baseColorTexture, &source.normalTexture, &source.metallicRoughnessTexture,
                &source.occlusionTexture, &source.emissiveTexture
            };
            for (std::size_t slot = 0; slot < refs.size(); ++slot) {
                if (*refs[slot]) {
                    auto& target = materialDescs[i].textures[slot];
                    const int threshold = slot == slotIndex(TextureSlot::BaseColor) &&
                        source.alphaMode == ModelAlphaMode::Mask
                        ? maskThreshold(source.baseColorFactor.a, source.alphaCutoff) : 0;
                    target = resolve(**refs[slot], slot, threshold);
                    if (!target.valid()) {
                        Log::error("Failed to upload material ", i, " texture slot ", slot);
                        return {};
                    }
                }
            }

            const auto handle = createMaterial(materialDescs[i]);

            if (!handle.valid()) {
                Log::error("Failed to create model material ", i);
                return {};
            }

            materialHandles[i] = handle;
            model.ownedMaterials.push_back(handle);
        }

        const auto defaultMaterial = createMaterial(*defaultMaterialDesc);

        if (!defaultMaterial.valid()) {
            Log::error("Failed to create default model material");
            return {};
        }

        model.ownedMaterials.push_back(defaultMaterial);

        for (std::size_t meshIndex = 0; meshIndex < data.meshes.size(); ++meshIndex) {
            const auto& sourceMesh = data.meshes[meshIndex];
            auto& targetMesh = model.meshes[meshIndex];

            targetMesh.primitives.reserve(sourceMesh.primitives.size());

            for (const auto& sourcePrimitive : sourceMesh.primitives) {
                const MaterialHandle material = sourcePrimitive.material.has_value()
                    ? materialHandles[*sourcePrimitive.material]
                    : defaultMaterial;

                const auto mesh = createMesh(sourcePrimitive.mesh);

                if (!mesh.valid()) {
                    Log::error("Failed to create GPU mesh for model mesh ", meshIndex);
                    return {};
                }

                model.ownedMeshes.push_back(mesh);
                targetMesh.primitives.push_back(ModelPrimitiveResource{ mesh, material });
            }
        }

        for (const auto& node : data.nodes) {
            model.nodes.push_back(ModelNodeResource{ node.world, node.mesh });
        }

        const ModelHandle handle = m_Models.add(std::move(model));
        cleanup.dismiss();
        return handle;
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

    bool Renderer::prepareShadow() {
        m_ShadowLightIndex = -1;
        m_ShadowViewProjection = glm::mat4(1.0f);

        for (std::size_t i = 0; i < m_Lights.size(); ++i) {
            const Light& light = m_Lights[i];

            if (light.type == LightType::Directional && light.castsShadows) {
                m_ShadowLightIndex = static_cast<int>(i);
                break;
            }
        }

        if (m_ShadowLightIndex < 0) {
            return true;
        }

        const Light& light = m_Lights[static_cast<std::size_t>(m_ShadowLightIndex)];
        const glm::vec3 focus(0.0f);
        const glm::vec3 toLight = -light.rayDirection;

        glm::vec3 up(0.0f, 1.0f, 0.0f);

        if (std::abs(glm::dot(toLight, up)) > 0.99f) {
            up = glm::vec3(0.0f, 0.0f, 1.0f);
        }

        const glm::mat4 lightView = glm::lookAt(focus + toLight * directionalShadowDistance, focus, up);

        const glm::mat4 lightProjection = glm::ortho(
            -directionalShadowHalfExtent,
            directionalShadowHalfExtent,
            -directionalShadowHalfExtent,
            directionalShadowHalfExtent,
            directionalShadowNear,
            directionalShadowFar
        );

        m_ShadowViewProjection = lightProjection * lightView;

        return true;
    }

    bool Renderer::buildQueues() {
        m_OpaqueQueue.clear();
        m_TransparentQueue.clear();
        m_ShadowQueue.clear();

        if (m_Items.size() > std::numeric_limits<std::uint32_t>::max()) {
            Log::error("Too many submitted render items");
            return false;
        }

        const auto frustum = Frustum::fromViewProjection(m_View.projection * m_View.view);

        if (!frustum) {
            Log::error("Failed to extract camera frustum");
            return false;
        }

        std::optional<Frustum> shadowFrustum;

        if (m_ShadowLightIndex >= 0) {
            shadowFrustum = Frustum::fromViewProjection(m_ShadowViewProjection);

            if (!shadowFrustum) {
                Log::error("Failed to extract directional shadow frustum");
                return false;
            }
        }

        m_OpaqueQueue.reserve(m_Items.size());
        m_TransparentQueue.reserve(m_Items.size());
        m_ShadowQueue.reserve(m_Items.size());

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

            const bool masked = material->desc.state.blend == BlendMode::AlphaTest;
            const bool transparent = material->desc.state.blend == BlendMode::AlphaBlend;

            // Preserve submission-order requirements for opaque materials.
            if (!transparent && (!material->desc.state.depthTest || !material->desc.state.depthWrite)) {
                canSortOpaque = false;
            }

            if (shadowFrustum && !transparent &&
                (item.flags & RenderFlags::CastsShadow) != 0 &&
                shadowFrustum->mayIntersect(worldBounds)) {

                const auto shadowKey = makeShadowSortKey(item.mesh, masked, item.material);

                if (!shadowKey.has_value()) {
                    Log::error("Failed to construct shadow sort key");
                    return false;
                }

                m_ShadowQueue.push_back({ *shadowKey, static_cast<std::uint32_t>(i) });
            }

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

            const auto key = makeOpaqueSortKey(material->desc.shader, item.material, item.mesh, viewDepth, masked);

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
        std::sort(m_ShadowQueue.begin(), m_ShadowQueue.end(), byKeyThenSubmission);

        m_Stats.queuedItems = m_OpaqueQueue.size() + m_TransparentQueue.size();

        return true;
    }

    void Renderer::executeShadowQueue(const std::vector<DrawCommand>& queue, gfx::GlState&, RendererStats& stats) {
        const ShaderProgram* active = nullptr;
        MeshHandle currentMesh{};
        MaterialHandle currentMask{};
        for (const DrawCommand& command : queue) {
            const RenderItem& item = m_Items[command.itemIndex];
            const auto* mesh = m_Meshes.get(item.mesh);
            const auto* material = m_Materials.get(item.material);
            if (!mesh || !material) {
                continue;
            }
            const auto& desc = material->desc;
            const bool masked = desc.state.blend == BlendMode::AlphaTest;
            const auto* program = masked ? &m_MaskedShadowShader : &m_ShadowShader;
            if (program != active) {
                program->activate();
                active = program;
                ++stats.shaderBinds;
            }
            if (masked && currentMask != item.material) {
                constexpr auto slot = slotIndex(TextureSlot::BaseColor);
                const auto* base = m_Textures.get(desc.textures[slot]);
                if (!base) {
                    continue;
                }
                base->bindToUnit(static_cast<unsigned int>(slot));
                active->write("uAlphaFactor", desc.params.baseColor.a);
                active->write("uAlphaCutoff", desc.params.alphaCutoff);
                currentMask = item.material;
                ++stats.materialBinds;
            }

            if (item.mesh != currentMesh) {
                mesh->bind();
                currentMesh = item.mesh;
                ++stats.meshBinds;
            }

            active->writeModel(item.world);

            for (std::size_t s = 0; s < mesh->getSubmeshes().size(); ++s) {
                mesh->drawBoundSubmesh(s);
                ++stats.drawCalls;
            }
        }
    }

    void Renderer::execute(const std::vector<DrawCommand>& queue, QueueKind kind, gfx::GlState& state, RendererStats& stats) {
        if (kind == QueueKind::Shadow) {
            executeShadowQueue(queue, state, stats);
            return;
        }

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

                ++stats.shaderBinds;
            }

            // Apply the material only when it changes.
            if (item.material != currentMaterial) {
                RenderState materialState = material->desc.state;

                // The transparent pass never writes depth, so it cannot hide
                // transparent fragments drawn later or geometry behind it.
                if (kind == QueueKind::Transparent) {
                    materialState.depthWrite = false;
                }

                const bool masked = materialState.blend == BlendMode::AlphaTest;
                state.setAlphaToCoverage(masked && m_SampleCount > 1);
                if (masked) {
                    shader->write("uAlphaCutoff", material->desc.params.alphaCutoff);
                    shader->write("uUseCoverage", m_SampleCount > 1 ? 1 : 0);
                }
                state.apply(materialState);

                material->parameters.bindBase(MaterialBinding);
                const auto normalSlot = slotIndex(TextureSlot::Normal);
                if (shader->hasNormalMatrix() &&
                    material->desc.textures[normalSlot] != m_DefaultTextures[normalSlot]) {
                    shader->write("uNormalScale", material->desc.params.normalScale);
                }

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

                ++stats.materialBinds;
            }

            // Bind geometry only when the mesh changes.
            if (item.mesh != currentMesh) {
                mesh->bind();

                currentMesh = item.mesh;

                ++stats.meshBinds;
            }

            state.setFrontFaceClockwise(mirrored);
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

                ++stats.drawCalls;
            }

            ++stats.renderedItems;
        }
        state.setAlphaToCoverage(false);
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

    bool Renderer::setShadowSettings(const ShadowSettings& settings) {
        if (!std::isfinite(settings.depthBias) || settings.depthBias < 0.0f ||
            !std::isfinite(settings.normalBias) || settings.normalBias < 0.0f) {

            Log::error("Shadow bias settings must be finite and non-negative");
            return false;
        }

        m_ShadowSettings = settings;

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

        if (view.prefiltered.valid() && !isAlive(view.prefiltered)) {
            Log::error("RenderView references a stale prefiltered cubemap");
            return false;
        }

        m_View = view;

        if (!std::isfinite(view.diffuseIblStrength) || view.diffuseIblStrength < 0.0f) {
            Log::error("Diffuse IBL strength must be finite and non-negative");
            return false;
        }
        if (view.irradiance.valid() && !isAlive(view.irradiance)) {
            Log::error("RenderView references a stale irradiance cubemap");
            return false;
        }

        m_Stats = {};
        m_GlState.resetFrameStats();
        m_Items.clear();
        m_Lights.clear();
        m_OpaqueQueue.clear();
        m_TransparentQueue.clear();
        m_ShadowQueue.clear();
        m_DebugLines.clear();
        m_ShadowLightIndex = -1;
        m_ShadowViewProjection = glm::mat4(1.0f);
        m_FrameActive = true;

        return true;
    }

    bool Renderer::submitLight(const Light& light) {
        if (!m_FrameActive || m_Lights.size() >= MaxLights) {
            return false;
        }

        if (light.castsShadows && light.type != LightType::Directional) {
            Log::error("Only directional lights can cast shadows");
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

    bool Renderer::submitModel(ModelHandle modelHandle, const glm::mat4& rootTransform, std::uint32_t flags) {
        if (!m_FrameActive) {
            return false;
        }

        const auto* model = m_Models.get(modelHandle);

        if (!model || !isFiniteAffineTransform(rootTransform)) {
            return false;
        }

        // Validate the whole submission before appending any items.
        for (const auto& node : model->nodes) {
            const glm::mat4 world = rootTransform * node.world;

            if (node.mesh >= model->meshes.size() || !isFiniteAffineTransform(world)) {
                return false;
            }

            for (const auto& primitive : model->meshes[node.mesh].primitives) {
                if (!isAlive(primitive.mesh) || !isMaterialReady(primitive.material)) {
                    return false;
                }
            }
        }

        for (const auto& node : model->nodes) {
            const glm::mat4 world = rootTransform * node.world;

            for (const auto& primitive : model->meshes[node.mesh].primitives) {
                const RenderItem item{ primitive.mesh, primitive.material, world, flags };

                if (!submit(item)) {
                    return false;
                }
            }
        }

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

        const auto cleanup = makeScopeExit([this]() noexcept {
            m_Items.clear();
            m_Lights.clear();
            m_OpaqueQueue.clear();
            m_TransparentQueue.clear();
            m_ShadowQueue.clear();
            m_DebugLines.clear();
            m_ShadowLightIndex = -1;
            m_ShadowViewProjection = glm::mat4(1.0f);
            ShaderProgram::deactivate();
            m_FrameActive = false;
            });
        (void)cleanup;

        if (!prepareShadow() || !buildQueues()) {
            return false;
        }

        const FrameData frame = packFrame(m_View);
        
        const GpuCubemap* irradiance = m_Cubemaps.get(m_View.irradiance);
        LightData lighting = packLights(
            m_Lights,
            m_ShadowLightIndex,
            m_ShadowViewProjection,
            m_ShadowSettings
        );
        lighting.ambient[3] = irradiance ? m_View.diffuseIblStrength : -1.0f;

        const GpuCubemap* prefiltered = m_Cubemaps.get(m_View.prefiltered);
        lighting.countAndReserved[2] = prefiltered ? 1 : 0;

        if (!m_FrameUniforms.upload(&frame, sizeof(frame)) || !m_LightUniforms.upload(&lighting, sizeof(lighting))) {
            Log::error("Failed to upload frame uniform data");
            return false;
        }

        m_FrameUniforms.bindBase(FrameBinding);
        m_LightUniforms.bindBase(LightBinding);

        const GpuCubemap* skybox = m_Cubemaps.get(m_SkyboxCubemap);
        const bool shadowsEnabled = m_ShadowLightIndex >= 0;
        const gfx::Framebuffer* shadowMap = shadowsEnabled ? &m_ShadowPass->shadowMap() : nullptr;

        PassContext context{
            m_View,
            m_OpaqueQueue,
            m_TransparentQueue,
            m_ShadowQueue,
            m_OpaquePass->sceneTarget(),
            shadowMap,
            m_GlState,
            m_Stats,
            static_cast<QueueExecutor&>(*this),
            skybox,
            irradiance,
            prefiltered,
            m_BrdfLut,
            m_Wireframe,
            shadowsEnabled
        };

        for (const auto& pass : m_Passes) {
            if (!pass->execute(context)) {
                return false;
            }
        }

        m_Stats.skippedItems = m_Stats.submittedItems - m_Stats.frustumCulled - m_Stats.renderedItems;
        m_Stats.stateChanges = m_GlState.getChangeCount();

        return true;
    }
}