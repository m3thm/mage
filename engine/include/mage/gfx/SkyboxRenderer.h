#pragma once

#include <mage/gfx/GpuCubemap.h>
#include <mage/gfx/ShaderProgram.h>

#include <glm/glm.hpp>

namespace mage::gfx {

    class SkyboxRenderer {
    public:
        SkyboxRenderer() = default;
        ~SkyboxRenderer();

        SkyboxRenderer(const SkyboxRenderer&) = delete;
        SkyboxRenderer& operator=(const SkyboxRenderer&) = delete;

        SkyboxRenderer(SkyboxRenderer&&) = delete;
        SkyboxRenderer& operator=(SkyboxRenderer&&) = delete;

        bool init();
        void shutdown() noexcept;

        // Expects the destination framebuffer and GlState to be set.
        // The projection must use a rotation-only view so the cube stays around the camera.
        void draw(const GpuCubemap& cubemap, const glm::mat4& viewProjection);

    private:
        ShaderProgram m_Shader;
        unsigned int m_VertexArray = 0;
        unsigned int m_VertexBuffer = 0;
        bool m_Initialized = false;

        void release() noexcept;
    };

}