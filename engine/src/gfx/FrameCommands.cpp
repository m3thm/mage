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
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }

}