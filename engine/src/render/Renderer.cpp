#include <mage/render/Renderer.h>
#include <mage/core/Log.h>
#include "RenderUtils.h"
#include <mage/render/UniformData.h>
#include <mage/core/Frustum.h>
#include <mage/core/Color.h>
#include <mage/gfx/EnvironmentBaker.h>
#include <mage/gfx/FrameCommands.h>
#include <mage/render/ShadowMatrix.h>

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
                    view.specularIblStrength
                },
                packVector(glm::vec4(view.fog.color, view.fog.density)),
                { view.fog.start, view.fog.baseHeight, view.fog.heightFalloff, 0.0f }
            };
        }

        constexpr float directionalShadowFar = 64.0f;

        constexpr const char* shadowVertexSource = R"GLSL(
#version 330 core

layout(location = 0) in vec3 vertexPosition;
#ifdef MAGE_SKIN
layout(location=4) in uvec4 jointIds;
layout(location=5) in vec4 weights;
layout(std140) uniform JointData { mat4 joints[128]; };
mat4 skinMatrix() {
    return weights.x*joints[jointIds.x] + weights.y*joints[jointIds.y]
         + weights.z*joints[jointIds.z] + weights.w*joints[jointIds.w];
}
#endif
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
    vec4 point=vec4(vertexPosition,1.0);
#ifdef MAGE_SKIN
    point=vec4((skinMatrix()*point).xyz,1.0);
#endif
    gl_Position=lighting.shadowViewProjection*uModel*point;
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

        // Authored as display sRGB values; converted once for linear scene rendering.
        const glm::vec3 sceneAmbientColor = color::srgbToLinear(glm::vec3(0.075f, 0.085f, 0.10f));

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

        bool isFiniteAffineTransform(const glm::mat4& matrix) noexcept {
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
            if (!m_Resources.init()) {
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

            {
                auto program = ShaderProgram::fromSources(withFeatures(shadowVertexSource, false, true),
                    withFeatures(shadowFragmentSource, false, true));
                if (!program.isValid() || !program.hasModelMatrix() ||
                    !program.connectUniformBlock("LightData", LightBinding, sizeof(LightData))) {
                    Log::error("Failed to initialize cutout shadow shader");
                    shutdown();
                    return false;
                }
                program.activate();
                program.write("uBaseColorMap", static_cast<int>(slotIndex(TextureSlot::BaseColor)));
                ShaderProgram::deactivate();
                m_MaskedShadowShader = std::move(program);
            }

            static_assert(sizeof(glm::mat4) == 64);
            if (!m_Joints.allocate(MaxJoints * sizeof(glm::mat4), UniformUsage::Dynamic)) {
                shutdown(); return false;
            }
            for (bool mask : {false, true}) {
                auto v = withFeatures(shadowVertexSource, false, mask);
                v.insert(v.find("#version 330 core") + 17, "\n#define MAGE_SKIN 1\n");
                auto& program = mask ? m_SkinMask : m_SkinShadow;
                program = ShaderProgram::fromSources(v, withFeatures(shadowFragmentSource, false, mask));
                if (!program.isValid() || !program.hasModelMatrix() ||
                    !program.connectUniformBlock("LightData", LightBinding, sizeof(LightData)) ||
                    !program.connectUniformBlock("JointData", 3, MaxJoints * sizeof(glm::mat4))) {
                    shutdown(); return false;
                }
                if (mask) {
                    program.activate();
                    program.write("uBaseColorMap", static_cast<int>(slotIndex(TextureSlot::BaseColor)));
                    ShaderProgram::deactivate();
                }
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
        m_Output.release();
        m_TextureOutput = false;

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

        m_Joints.release();
        m_SkinShadow = ShaderProgram{};
        m_SkinMask = ShaderProgram{};

        m_ShadowLightIndex = -1;
        m_ShadowViewProjection = glm::mat4(1.0f);
        m_ShadowSettings = {};

        m_FrameUniforms.release();
        m_LightUniforms.release();

        m_Width = 0;
        m_Height = 0;
        m_Wireframe = false;
        m_SampleCount = 1;

        m_Resources.shutdown();
        m_BrdfLut = GpuTexture{};

        m_Initialized = false;

        m_GlState.invalidate();
        m_GlState.resetFrameStats();

        m_Stats = {};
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
        const auto matrix = directionalShadowMatrix(m_View.position, m_View.view,
            light.rayDirection, m_ShadowSettings.boxSize,
            m_ShadowPass->shadowMap().getWidth());
        if (!matrix) return false;
        m_ShadowViewProjection = *matrix;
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
            const auto* mesh = m_Resources.m_Meshes.get(item.mesh);
            const auto* material = m_Resources.m_Materials.get(item.material);

            if (!mesh || !material || !m_Resources.materialResourcesAlive(material->desc)) {
                continue;
            }

            const AABB& worldBounds = m_Items[i].bounds;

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

                const auto key = *shadowKey | (std::uint64_t(mesh->skinned()) << 61);
                m_ShadowQueue.push_back({ key,static_cast<std::uint32_t>(i) });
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

                // Preserve all 28 depth bits, then group by skin path and material.
                const auto sorted = ((*key >> 32) << 33) |
                    (std::uint64_t(mesh->skinned()) << 32) | (*key & 0xffffffffULL);
                m_TransparentQueue.push_back({ sorted,static_cast<std::uint32_t>(i) });
                
                continue;
            }

            const auto key = makeOpaqueSortKey(m_Items[i].program, item.material, item.mesh, viewDepth, masked);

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

    bool Renderer::bindPose(const Submission& item) {
        if (item.palette.empty()) return true;
        std::array<glm::mat4, MaxJoints> buffer;
        buffer.fill(glm::mat4(1));
        std::copy(item.palette.begin(), item.palette.end(), buffer.begin());
        if (!m_Joints.upload(buffer.data(), sizeof(buffer))) {
            m_JointError = true;
            return false;
        }
        m_Joints.bindBase(3);
        return true;
    }

    void Renderer::executeShadowQueue(const std::vector<DrawCommand>& queue, gfx::GlState&, RendererStats& stats) {
        const ShaderProgram* active = nullptr;
        MeshHandle currentMesh{};
        MaterialHandle currentMask{};
        for (const DrawCommand& command : queue) {
            const RenderItem& item = m_Items[command.itemIndex];
            const auto* mesh = m_Resources.m_Meshes.get(item.mesh);
            const auto* material = m_Resources.m_Materials.get(item.material);
            if (!mesh || !material) {
                continue;
            }
            const auto& desc = material->desc;
            const bool masked = desc.state.blend == BlendMode::AlphaTest;
            if (!bindPose(m_Items[command.itemIndex])) return;
            const auto* program = mesh->skinned() ? (masked ? &m_SkinMask : &m_SkinShadow)
                : (masked ? &m_MaskedShadowShader : &m_ShadowShader);
            if (program != active) {
                program->activate();
                active = program;
                currentMask = {};
                ++stats.shaderBinds;
            }
            if (masked && currentMask != item.material) {
                constexpr auto slot = slotIndex(TextureSlot::BaseColor);
                const auto* base = m_Resources.m_Textures.get(desc.textures[slot]);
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

            const auto* mesh = m_Resources.m_Meshes.get(item.mesh);
            const auto* material = m_Resources.m_Materials.get(item.material);

            if (!mesh || !material || !m_Resources.materialResourcesAlive(material->desc)) {
                continue;
            }

            const auto& submitted = m_Items[command.itemIndex];
            if (!bindPose(submitted)) return;
            const auto* shader = m_Resources.m_Shaders.get(submitted.program);
            if (!shader) continue;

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
            if (submitted.program != currentShader) {
                shader->activate();

                currentShader = submitted.program;
                currentMaterial = {};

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
                    material->desc.textures[normalSlot] != m_Resources.m_DefaultTextures[normalSlot]) {
                    shader->write("uNormalScale", material->desc.params.normalScale);
                }

                for (std::size_t slot = 0;
                    slot < material->desc.textures.size();
                    ++slot) {

                    const auto* texture = m_Resources.m_Textures.get(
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

    bool Renderer::setTextureOutput(bool enabled) {
        if (!m_Initialized || m_FrameActive) return false;
        if (enabled != m_TextureOutput) {
            m_Output.release();
            m_TextureOutput = enabled;
        }
        return true;
    }

    void Renderer::onResize(int width, int height) {
        if (m_FrameActive || width < 0 || height < 0) return;
        if (width == m_Width && height == m_Height &&
            (!m_Initialized || hasValidTargets())) return;
        m_Output.release();
        m_Width = width;
        m_Height = height;
        if (m_Initialized) recreateTargets(width, height);
    }

    void Renderer::prepareWindowForUi(int width, int height) {
        if (!m_Initialized || m_FrameActive || width <= 0 || height <= 0) return;
        gfx::Framebuffer::bindDefault();
        if (m_TextureOutput) {
            gfx::clearFrame(m_GlState, width, height, 0.045f, 0.05f, 0.06f, 1.0f);
        }
        else {
            gfx::setViewport(width, height);
        }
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

        if (!m_Resources.isAlive(cubemap)) {
            Log::error("Cannot set skybox to an invalid cubemap");

            return false;
        }

        m_SkyboxCubemap = cubemap;

        return true;
    }

    bool Renderer::setShadowSettings(const ShadowSettings& settings) {
        if (m_FrameActive || !validShadowSize(settings.boxSize) ||
            !std::isfinite(settings.depthBias) || settings.depthBias < 0.0f ||
            !std::isfinite(settings.normalBias) || settings.normalBias < 0.0f) {
            Log::error("Invalid shadow settings or active frame");
            return false;
        }

        m_ShadowSettings = settings;

        return true;
    }

    bool Renderer::beginFrame(const RenderView& view) {
        if (!m_Initialized || m_FrameActive || m_Width <= 0 || m_Height <= 0 || !hasValidTargets()) {
            return false;
        }

        // Lazy allocation also handles switching mode at the same dimensions.
        if (m_TextureOutput && !m_Output.isValid() &&
            !m_Output.create({ m_Width, m_Height, 1,
                gfx::FramebufferLayout::ColorAndDepth, gfx::FramebufferColor::RGBA8 })) {
            gfx::Framebuffer::bindDefault();
            return false;
        }

        if (!view.color.isValid() || !view.fog.isValid() ||
            !std::isfinite(view.specularIblStrength) || view.specularIblStrength < 0.0f) {
            Log::error("Invalid color grading, fog or specular IBL settings");
            return false;
        }

        if (!std::isfinite(view.exposure) || view.exposure < 0.0f) {
            Log::error("RenderView exposure must be finite and non-negative");
            return false;
        }

        if (view.prefiltered.valid() && !m_Resources.isAlive(view.prefiltered)) {
            Log::error("RenderView references a stale prefiltered cubemap");
            return false;
        }

        m_View = view;

        if (!std::isfinite(view.diffuseIblStrength) || view.diffuseIblStrength < 0.0f) {
            Log::error("Diffuse IBL strength must be finite and non-negative");
            return false;
        }
        if (view.irradiance.valid() && !m_Resources.isAlive(view.irradiance)) {
            Log::error("RenderView references a stale irradiance cubemap");
            return false;
        }

        m_Stats = {};
        m_GlState.resetFrameStats();
        m_Items.clear();
        m_JointError = false;
        m_Lights.clear();
        m_OpaqueQueue.clear();
        m_TransparentQueue.clear();
        m_ShadowQueue.clear();
        m_DebugLines.clear();
        m_ShadowLightIndex = -1;
        m_ShadowViewProjection = glm::mat4(1.0f);
        m_FrameActive = true;
        m_Resources.m_FrameActive = true;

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
        if (!m_FrameActive || !isFiniteAffineTransform(item.world) ||
            !m_Resources.isMaterialReady(item.material) ||
            (item.joints == nullptr) != (item.jointCount == 0) || item.jointCount > MaxJoints)
            return false;
        const auto* mesh = m_Resources.m_Meshes.get(item.mesh);
        const auto* mat = m_Resources.m_Materials.get(item.material);
        if (!mesh || !mat || (!mesh->skinned() && item.jointCount)) return false;
        Submission s{};
        static_cast<RenderItem&>(s) = item;
        s.joints = nullptr;
        s.jointCount = 0;
        s.program = mesh->skinned() ? mat->skinnedShader : mat->desc.shader;
        if (!m_Resources.m_Shaders.contains(s.program)) return false;
        if (mesh->skinned()) {
            if (item.joints) {
                if (item.jointCount < mesh->boxes().size()) return false;
                s.palette.assign(item.joints, item.joints + item.jointCount);
                for (const auto& m : s.palette) if (!validJointMatrix(m)) return false;
            }
            else s.palette.assign(mesh->boxes().size(), glm::mat4(1));
            s.bounds = posedBounds(mesh->boxes(), s.palette).transformed(item.world);
        }
        else s.bounds = mesh->getBounds().transformed(item.world);
        if (!s.bounds.isValid()) return false;
        m_Items.push_back(std::move(s));
        ++m_Stats.submittedItems;
        return true;
    }

    bool Renderer::submitModel(ModelHandle handle, const glm::mat4& root,
        std::uint32_t flags, const Pose* local, bool showBounds) {
        if (!m_FrameActive || !isFiniteAffineTransform(root)) return false;
        const auto* model = m_Resources.m_Models.get(handle);
        if (!model) return false;
        const auto pose = evaluatePose(model->nodes, model->skins, local);
        if (!pose) return false;
        const auto first = m_Items.size();
        const auto previous = m_Stats.submittedItems;
        auto rollback = makeScopeExit([&]() noexcept {
            m_Items.resize(first);
            m_Stats.submittedItems = previous;
            });
        for (std::size_t i = 0; i < model->nodes.size(); ++i) {
            const auto& n = model->nodes[i];
            if (!n.mesh) continue;
            if (*n.mesh >= model->meshes.size()) return false;
            const auto world = n.skin ? root : root * pose->world[i];
            for (const auto& part : model->meshes[*n.mesh].primitives) {
                RenderItem item{ part.mesh,part.material,world,flags };
                if (n.skin) {
                    const auto& palette = pose->palettes[*n.skin];
                    item.joints = palette.data();
                    item.jointCount = static_cast<std::uint32_t>(palette.size());
                }
                if (!submit(item)) return false;
            }
        }
        rollback.dismiss();
        if (showBounds)
            for (auto i = first; i < m_Items.size(); ++i)
                submitDebugBox(m_Items[i].bounds, glm::vec3(0, 1, 0));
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
            gfx::Framebuffer::bindDefault();
            m_FrameActive = false;
            m_Resources.m_FrameActive = false;
            });
        (void)cleanup;

        if (!prepareShadow() || !buildQueues()) {
            return false;
        }

        const FrameData frame = packFrame(m_View);

        const GpuCubemap* irradiance = m_Resources.m_Cubemaps.get(m_View.irradiance);
        LightData lighting = packLights(
            m_Lights,
            m_ShadowLightIndex,
            m_ShadowViewProjection,
            m_ShadowSettings
        );
        lighting.ambient[3] = irradiance ? m_View.diffuseIblStrength : -1.0f;

        const GpuCubemap* prefiltered = m_Resources.m_Cubemaps.get(m_View.prefiltered);
        lighting.countAndReserved[2] = prefiltered ? 1 : 0;

        if (!m_FrameUniforms.upload(&frame, sizeof(frame)) || !m_LightUniforms.upload(&lighting, sizeof(lighting))) {
            Log::error("Failed to upload frame uniform data");
            return false;
        }

        m_FrameUniforms.bindBase(FrameBinding);
        m_LightUniforms.bindBase(LightBinding);

        const GpuCubemap* skybox = m_Resources.m_Cubemaps.get(m_SkyboxCubemap);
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
            shadowsEnabled,
            m_TextureOutput ? &m_Output : nullptr
        };

        for (const auto& pass : m_Passes) {
            if (!pass->execute(context) || m_JointError) {
                return false;
            }
        }

        m_Stats.skippedItems = m_Stats.submittedItems - m_Stats.frustumCulled - m_Stats.renderedItems;
        m_Stats.stateChanges = m_GlState.getChangeCount();

        return true;
    }
}