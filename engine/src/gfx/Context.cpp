#include <mage/gfx/Context.h>
#include <mage/core/Log.h>

#include <glad/glad.h>

namespace mage::gfx {

    bool initializeOpenGL(ProcLoader loader) {
        if (!loader || !gladLoadGLLoader(loader)) {
            Log::error("Failed to initialize GLAD");
            return false;
        }

        if (!GLAD_GL_VERSION_3_3) {
            Log::error("OpenGL 3.3 or newer is required");
            return false;
        }

        Log::info("OpenGL version: ", reinterpret_cast<const char*>(glGetString(GL_VERSION)));
        Log::info("GPU renderer: ", reinterpret_cast<const char*>(glGetString(GL_RENDERER)));

        return true;
    }

}