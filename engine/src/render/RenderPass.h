#pragma once

#include <mage/render/QueueExecutor.h>
#include <mage/render/RenderView.h>

#include <vector>

namespace mage {

    struct RendererStats;

    class GpuCubemap;
    class GpuTexture;

    namespace gfx {
        class Framebuffer;
        class GlState;
    }

    struct PassContext {
        const RenderView& view;
        const std::vector<DrawCommand>& opaqueQueue;
        const std::vector<DrawCommand>& transparentQueue;
        const std::vector<DrawCommand>& shadowQueue;
        gfx::Framebuffer& sceneColor;
        const gfx::Framebuffer* shadowMap;
        gfx::GlState& state;
        RendererStats& stats;
        QueueExecutor& queues;
        const GpuCubemap* skybox;
        const GpuCubemap* irradiance;
        const GpuCubemap* prefiltered;
        const GpuTexture& brdfLut;
        bool wireframe;
        bool shadowsEnabled;
        const gfx::Framebuffer* output = nullptr;
    };

    class RenderPass {
    public:
        virtual ~RenderPass() = default;

        virtual bool init() { return true; }
        virtual void shutdown() noexcept {}

        virtual bool resize(int, int) { return true; }
        virtual bool hasValidTargets(int, int) const noexcept { return true; }
        virtual void releaseTargets() noexcept {}

        virtual bool execute(PassContext& context) = 0;
    };

}