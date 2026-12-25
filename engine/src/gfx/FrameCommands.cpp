#include <mage/gfx/FrameCommands.h>

#include <glad/glad.h>

namespace mage::gfx {
    void setViewport(int width, int height) {
        glViewport(0, 0, width, height);
    }

    void clearFrame(GlState& state, int width, int height, float red, float green, float blue, float alpha) {
        glViewport(0, 0, width, height);

        glClearColor(red, green, blue, alpha);

        state.setDepthWrite(true);

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }

    void clearDepth(GlState& state, int width, int height, float depth) {
        glViewport(0, 0, width, height);

        glClearDepth(static_cast<GLdouble>(depth));

        state.setDepthWrite(true);

        glClear(GL_DEPTH_BUFFER_BIT);
    }

}