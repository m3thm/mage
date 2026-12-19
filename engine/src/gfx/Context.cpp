#include <mage/gfx/Context.h>
#include <mage/core/Log.h>

#include <glad/glad.h>

namespace mage::gfx {

    bool initializeOpenGL(ProcLoader loader) {
        if (!loader) {
            Log::error("No OpenGL procedure loader supplied");
            return false;
        }

        const bool loaded = gladLoadGLLoader(loader) != 0;

        if (!loaded || !GLAD_GL_VERSION_3_3) {
            Log::error("Could not load the required OpenGL 3.3 API");
            return false;
        }

        const auto* version = glGetString(GL_VERSION);
        const auto* renderer = glGetString(GL_RENDERER);

        if (!version || !renderer) {
            Log::error("OpenGL context identification failed");
            return false;
        }

        Log::info("OpenGL version: ", reinterpret_cast<const char*>(version));

        Log::info("GPU renderer: ", reinterpret_cast<const char*>(renderer));

        return true;
    }

}