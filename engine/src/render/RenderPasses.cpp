#include "RenderPasses.h"

#include <mage/core/Color.h>
#include <mage/core/Log.h>
#include <mage/gfx/FrameCommands.h>
#include <mage/gfx/RenderState.h>
#include <mage/render/Renderer.h>

#include <glm/glm.hpp>

namespace mage {

    namespace {
        // Authored as display sRGB values; converted once for linear scene rendering.
        const glm::vec3 sceneClearColor = color::srgbToLinear(glm::vec3(0.055f, 0.075f, 0.095f));

        void bindEnvironment(const PassContext& context) {
            if (context.irradiance) {
                context.irradiance->bindToUnit(IrradianceTextureUnit);
            }
            if (context.prefiltered) {
                context.prefiltered->bindToUnit(PrefilterTextureUnit);
                context.brdfLut.bindToUnit(BrdfLutTextureUnit);
            }
        }
    }

    bool ShadowPass::resize(int width, int height) {
        if (width <= 0 || height <= 0) {
            releaseTargets();
            return true;
        }

        if (m_ShadowTarget.isValid()) {
            return true;
        }

        if (!m_ShadowTarget.create({ MapResolution, MapResolution, 1, gfx::FramebufferLayout::DepthOnly })) {
            Log::error("Failed to create directional shadow map: ", MapResolution, " x ", MapResolution);
            return false;
        }

        return true;
    }

    bool ShadowPass::hasValidTargets(int, int) const noexcept {
        return m_ShadowTarget.isDepthOnly() &&
            m_ShadowTarget.getWidth() == MapResolution &&
            m_ShadowTarget.getHeight() == MapResolution;
    }

    void ShadowPass::releaseTargets() noexcept {
        m_ShadowTarget.release();
    }

    bool ShadowPass::execute(PassContext& context) {
        if (!context.shadowsEnabled) {
            return true;
        }

        m_ShadowTarget.bind();

        gfx::clearDepth(context.state, m_ShadowTarget.getWidth(), m_ShadowTarget.getHeight(), 1.0f);

        RenderState shadowState;
        shadowState.depthTest = true;
        shadowState.depthWrite = true;
        shadowState.depthFunction = DepthFunction::Less;
        shadowState.cull = CullMode::None;
        shadowState.blend = BlendMode::Opaque;
        shadowState.polygonOffset = true;
        shadowState.polygonOffsetFactor = 1.5f;
        shadowState.polygonOffsetUnits = 2.0f;

        context.state.setWireframe(false);
        context.state.setFrontFaceClockwise(false);
        context.state.apply(shadowState);

        if (!context.shadowQueue.empty()) {
            context.queues.execute(context.shadowQueue, QueueKind::Shadow, context.state, context.stats);
        }

        return true;
    }

    bool OpaquePass::resize(int width, int height) {
        releaseTargets();

        if (width <= 0 || height <= 0) {
            return true;
        }

        if (!m_SceneTarget.create({ width, height, m_SampleCount })) {
            Log::error("Failed to create scene framebuffer: ", width, " x ", height, " at ", m_SampleCount, " samples");

            return false;
        }

        return true;
    }

    bool OpaquePass::hasValidTargets(int width, int height) const noexcept {
        return m_SceneTarget.isValid() && m_SceneTarget.getWidth() == width && m_SceneTarget.getHeight() == height;
    }

    void OpaquePass::releaseTargets() noexcept {
        m_SceneTarget.release();
    }

    bool OpaquePass::execute(PassContext& context) {
        m_SceneTarget.bind();

        gfx::clearFrame(
            context.state,
            m_SceneTarget.getWidth(),
            m_SceneTarget.getHeight(),
            sceneClearColor.x,
            sceneClearColor.y,
            sceneClearColor.z,
            1.0f
        );

        if (context.shadowMap != nullptr) {
            context.shadowMap->bindDepthTexture(ShadowMapTextureUnit);
        }

        context.state.setWireframe(context.wireframe);

        bindEnvironment(context);

        context.queues.execute(context.opaqueQueue, QueueKind::Opaque, context.state, context.stats);

        return true;
    }

    bool SkyboxPass::init() {
        if (!m_Renderer.init()) {
            Log::error("Failed to initialize skybox renderer");
            return false;
        }

        return true;
    }

    void SkyboxPass::shutdown() noexcept {
        m_Renderer.shutdown();
    }

    bool SkyboxPass::execute(PassContext& context) {
        if (context.skybox == nullptr) {
            return true;
        }

        RenderState skyboxState;
        skyboxState.depthTest = true;
        skyboxState.depthWrite = false;
        skyboxState.depthFunction = DepthFunction::LessEqual;
        skyboxState.cull = CullMode::Back;
        skyboxState.blend = BlendMode::Opaque;

        context.state.setWireframe(false);
        context.state.setFrontFaceClockwise(false);
        context.state.apply(skyboxState);

        const glm::mat4 rotationOnlyView(glm::mat3(context.view.view));
        const glm::mat4 skyboxViewProjection = context.view.projection * rotationOnlyView;

        m_Renderer.draw(*context.skybox, skyboxViewProjection, context.view.skyboxPreviewLod);

        ++context.stats.drawCalls;
        ++context.stats.shaderBinds;

        return true;
    }

    bool TransparentPass::execute(PassContext& context) {
        if (!context.transparentQueue.empty()) {
            bindEnvironment(context);
            context.queues.execute(context.transparentQueue, QueueKind::Transparent,
                context.state, context.stats);
        }
        return true;
    }

    bool PresentationPass::init() {
        if (!m_Fullscreen.init()) {
            Log::error("Failed to initialize presentation renderer");
            return false;
        }

        return true;
    }

    void PresentationPass::shutdown() noexcept {
        m_Fullscreen.shutdown();
    }

    bool PresentationPass::resize(int width, int height) {
        releaseTargets();

        if (width <= 0 || height <= 0 || m_SampleCount <= 1) {
            return true;
        }

        if (!m_ResolveTarget.create({ width, height, 1 })) {
            Log::error("Failed to create resolve framebuffer: ", width, " x ", height);

            return false;
        }

        return true;
    }

    bool PresentationPass::hasValidTargets(int width, int height) const noexcept {
        if (m_SampleCount <= 1) {
            return true;
        }

        return m_ResolveTarget.isValid() && m_ResolveTarget.getWidth() == width && m_ResolveTarget.getHeight() == height;
    }

    void PresentationPass::releaseTargets() noexcept {
        m_ResolveTarget.release();
    }

    bool PresentationPass::execute(PassContext& context) {
        const gfx::Framebuffer* source = &context.sceneColor;

        if (context.sceneColor.isMultisampled()) {
            if (!context.sceneColor.resolveColorTo(m_ResolveTarget)) {
                Log::error("Failed to resolve MSAA scene target");

                return false;
            }

            source = &m_ResolveTarget;
        }

        RenderState presentationState;
        presentationState.depthTest = false;
        presentationState.depthWrite = false;
        presentationState.cull = CullMode::None;
        presentationState.blend = BlendMode::Opaque;

        context.state.setWireframe(false);
        context.state.apply(presentationState);

        if (context.output) context.output->bind();
        else gfx::Framebuffer::bindDefault();
        gfx::setViewport(context.sceneColor.getWidth(), context.sceneColor.getHeight());

        m_Fullscreen.draw(*source, context.view.exposure, context.view.color);

        ++context.stats.drawCalls;
        ++context.stats.shaderBinds;

        return true;
    }

    bool DebugOverlayPass::execute(PassContext& context) {
        if (m_DebugLines.isEmpty()) {
            return true;
        }

        RenderState debugState;
        debugState.depthTest = false;
        debugState.depthWrite = false;
        debugState.cull = CullMode::None;
        debugState.blend = BlendMode::Opaque;

        context.state.apply(debugState);

        m_DebugLines.draw(context.view.projection * context.view.view);

        ++context.stats.drawCalls;
        ++context.stats.shaderBinds;

        return true;
    }

}