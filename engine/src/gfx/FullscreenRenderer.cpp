#include <mage/gfx/FullscreenRenderer.h>
#include <mage/core/Log.h>

#include <glad/glad.h>
#include <cassert>
#include <cmath>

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
uniform float uExposure;

in vec2 vTextureCoordinate;

out vec4 fragmentColor;

vec3 linearToSrgb(vec3 value) {
    vec3 low = value * 12.92;
    vec3 high = 1.055 * pow(max(value, vec3(0.0)), vec3(1.0 / 2.4)) - 0.055;

    return mix(low, high, step(vec3(0.0031308), value));
}

void main() {
    vec3 sceneColor = max(texture(uSceneColor, vTextureCoordinate).rgb, vec3(0.0));

    vec3 exposedColor = sceneColor * uExposure;

    // Reinhard tone mapping compresses [0, infinity) into [0, 1).
    vec3 mappedColor = exposedColor / (exposedColor + vec3(1.0));

    vec3 encodedColor = linearToSrgb(mappedColor);

    fragmentColor = vec4(clamp(encodedColor, 0.0, 1.0), 1.0);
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

    void FullscreenRenderer::draw(const Framebuffer& source, float exposure) {
        assert(m_Initialized);

        if (!m_Initialized || !source.isValid() || !std::isfinite(exposure) || exposure < 0.0f) {
            Log::error("Cannot draw fullscreen presentation");
            return;
        }

        m_Shader.activate();
        m_Shader.write("uExposure", exposure);
        source.bindColorTexture(0);

        glBindVertexArray(m_VertexArray);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindVertexArray(0);

        ShaderProgram::deactivate();
    }

}