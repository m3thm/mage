#include <mage/gfx/FullscreenRenderer.h>
#include <mage/core/Log.h>

#include <glad/glad.h>

#include <cassert>

namespace mage::gfx {

    namespace {

        constexpr const char* fullscreenVertexSource = R"GLSL(
#version 330 core

out vec2 vTextureCoordinate;

void main() {
    vec2 position = vec2(
        gl_VertexID == 1 ? 3.0 : -1.0,
        gl_VertexID == 2 ? 3.0 : -1.0
    );

    vTextureCoordinate = position * 0.5 + 0.5;
    gl_Position = vec4(position, 0.0, 1.0);
}
)GLSL";

        constexpr const char* presentationFragmentSource = R"GLSL(
#version 330 core

uniform sampler2D uSceneColor;

in vec2 vTextureCoordinate;

out vec4 fragmentColor;

void main() {
    vec3 sceneColor = texture(uSceneColor, vTextureCoordinate).rgb;

    fragmentColor = vec4(sceneColor, 1.0);
}
)GLSL";

    }

    FullscreenRenderer::~FullscreenRenderer() {
        shutdown();
    }

    bool FullscreenRenderer::init() {
        if (m_Initialized) {
            Log::error("Fullscreen renderer is already initialized");
            return false;
        }

        m_Shader = ShaderProgram::fromSources(fullscreenVertexSource, presentationFragmentSource);

        if (!m_Shader.isValid()) {
            Log::error("Failed to create fullscreen presentation shader");
            return false;
        }

        if (glGetError() != GL_NO_ERROR) {
            Log::error("OpenGL error pending before fullscreen renderer initialization");
            release();
            return false;
        }

        glGenVertexArrays(1, &m_VertexArray);

        if (m_VertexArray == 0) {
            Log::error("Could not allocate fullscreen vertex array");
            release();
            return false;
        }

        glBindVertexArray(m_VertexArray);
        glBindVertexArray(0);

        m_Shader.activate();
        m_Shader.write("uSceneColor", 0);
        ShaderProgram::deactivate();

        if (glGetError() != GL_NO_ERROR) {
            Log::error("Fullscreen renderer initialization failed");
            release();
            return false;
        }

        m_Initialized = true;

        return true;
    }

    void FullscreenRenderer::shutdown() noexcept {
        release();
    }

    void FullscreenRenderer::release() noexcept {
        if (m_VertexArray != 0) {
            glDeleteVertexArrays(1, &m_VertexArray);
            m_VertexArray = 0;
        }

        m_Shader = ShaderProgram{};
        m_Initialized = false;
    }

    void FullscreenRenderer::draw(const Framebuffer& source) {
        assert(m_Initialized);

        if (!m_Initialized || !source.isValid()) {
            Log::error("Cannot draw fullscreen presentation");
            return;
        }

        m_Shader.activate();
        source.bindColorTexture(0);

        glBindVertexArray(m_VertexArray);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindVertexArray(0);

        ShaderProgram::deactivate();
    }

}