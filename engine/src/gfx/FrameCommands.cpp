#include <mage/gfx/FrameCommands.h>

#include <glad/glad.h>

namespace mage::gfx {

    void enableDepthTesting() {
        glEnable(GL_DEPTH_TEST);
    }

    void setWireframe(bool enabled) {
        glPolygonMode(GL_FRONT_AND_BACK, enabled ? GL_LINE : GL_FILL);
    }

    void clearFrame(int width, int height, float red, float green, float blue, float alpha) {
        glViewport(0, 0, width, height);
        glClearColor(red, green, blue, alpha);
        glDepthMask(GL_TRUE);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }

    void applyRenderState(const RenderState& state) {
        if (state.depthTest) {
            glEnable(GL_DEPTH_TEST);
        }
        else {
            glDisable(GL_DEPTH_TEST);
        }

        glDepthFunc(GL_LESS);
        glDepthMask(state.depthWrite ? GL_TRUE : GL_FALSE);

        if (state.cull == CullMode::None) {
            glDisable(GL_CULL_FACE);
        }
        else {
            glEnable(GL_CULL_FACE);
            glFrontFace(GL_CCW);

            glCullFace(state.cull == CullMode::Back ? GL_BACK : GL_FRONT);
        }

        glDisable(GL_BLEND);
    }

}