#pragma once

#include <mage/gfx/Framebuffer.h>
#include <mage/render/RenderView.h>
#include <mage/gfx/ShaderProgram.h>

namespace mage::gfx {

    class FullscreenRenderer {
    public:
        FullscreenRenderer() = default;
        ~FullscreenRenderer();

        FullscreenRenderer(const FullscreenRenderer&) = delete;
        FullscreenRenderer& operator=(const FullscreenRenderer&) = delete;

        FullscreenRenderer(FullscreenRenderer&&) = delete;
        FullscreenRenderer& operator=(FullscreenRenderer&&) = delete;

        bool init();
        void shutdown() noexcept;

        // Expects the destination framebuffer, viewport and GlState to be set.
        // Applies exposure, tone mapping and display encoding.
        void draw(const Framebuffer& source, float exposure, const ColorSettings& color = {});

    private:
        ShaderProgram m_Shader;
        unsigned int m_VertexArray = 0;
        bool m_Initialized = false;

        void release() noexcept;
    };

}