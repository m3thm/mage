#pragma once

#include "RenderPass.h"

#include <mage/gfx/DebugLineRenderer.h>
#include <mage/gfx/Framebuffer.h>
#include <mage/gfx/FullscreenRenderer.h>
#include <mage/gfx/SkyboxRenderer.h>

namespace mage {
    class ShadowPass final : public RenderPass {
    public:
        bool resize(int width, int height) override;
        bool hasValidTargets(int width, int height) const noexcept override;
        void releaseTargets() noexcept override;

        bool execute(PassContext& context) override;

        const gfx::Framebuffer& shadowMap() const noexcept {
            return m_ShadowTarget;
        }

    private:
        static constexpr int MapResolution = 2048;

        gfx::Framebuffer m_ShadowTarget;
    };

    class OpaquePass final : public RenderPass {
    public:
        explicit OpaquePass(int sampleCount) noexcept
            : m_SampleCount(sampleCount) {}

        bool resize(int width, int height) override;
        bool hasValidTargets(int width, int height) const noexcept override;
        void releaseTargets() noexcept override;

        bool execute(PassContext& context) override;

        gfx::Framebuffer& sceneTarget() noexcept {
            return m_SceneTarget;
        }

        const gfx::Framebuffer& sceneTarget() const noexcept {
            return m_SceneTarget;
        }

    private:
        gfx::Framebuffer m_SceneTarget;
        int m_SampleCount = 1;
    };

    class SkyboxPass final : public RenderPass {
    public:
        bool init() override;
        void shutdown() noexcept override;

        bool execute(PassContext& context) override;

    private:
        gfx::SkyboxRenderer m_Renderer;
    };

    class TransparentPass final : public RenderPass {
    public:
        bool execute(PassContext& context) override;
    };

    class PresentationPass final : public RenderPass {
    public:
        explicit PresentationPass(int sampleCount) noexcept
            : m_SampleCount(sampleCount) {}

        bool init() override;
        void shutdown() noexcept override;

        bool resize(int width, int height) override;
        bool hasValidTargets(int width, int height) const noexcept override;
        void releaseTargets() noexcept override;

        bool execute(PassContext& context) override;

    private:
        int m_SampleCount = 1;
        gfx::Framebuffer m_ResolveTarget;
        gfx::FullscreenRenderer m_Fullscreen;
    };

    class DebugOverlayPass final : public RenderPass {
    public:
        explicit DebugOverlayPass(gfx::DebugLineRenderer& debugLines) noexcept
            : m_DebugLines(debugLines) {}

        bool execute(PassContext& context) override;

    private:
        gfx::DebugLineRenderer& m_DebugLines;
    };

}