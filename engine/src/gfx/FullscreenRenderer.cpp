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
uniform int uFilmic;
uniform vec3 uGain;
uniform float uContrast;
uniform float uSaturation;

// Narkowicz ACES filmic approximation, evaluated per channel.
vec3 filmic(vec3 x) {
    x = min(x, vec3(65504.0));
    return clamp((x * (2.51 * x + 0.03)) /
        (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

in vec2 vTextureCoordinate;

out vec4 fragmentColor;

vec3 linearToSrgb(vec3 value) {
    vec3 low = value * 12.92;
    vec3 high = 1.055 * pow(max(value, vec3(0.0)), vec3(1.0 / 2.4)) - 0.055;

    return mix(low, high, step(vec3(0.0031308), value));
}

void main() {
    vec3 sceneColor = max(texture(uSceneColor, vTextureCoordinate).rgb, vec3(0.0));

    vec3 exposedColor = sceneColor * uExposure * uGain;
    vec3 mapped = uFilmic != 0 ? filmic(exposedColor)
        : exposedColor / (exposedColor + vec3(1.0));

    float luma = dot(mapped, vec3(0.2126, 0.7152, 0.0722));
    vec3 graded = mix(vec3(luma), mapped, uSaturation);
    graded = (graded - 0.18) * uContrast + 0.18;
    vec3 encodedColor = linearToSrgb(clamp(graded, 0.0, 1.0));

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

    void FullscreenRenderer::draw(const Framebuffer& source, float exposure, const ColorSettings& color) {
        assert(m_Initialized);

        if (!m_Initialized || !source.isValid() || !color.isValid() || !std::isfinite(exposure) || exposure < 0.0f) {
            Log::error("Cannot draw fullscreen presentation");
            return;
        }

        m_Shader.activate();
        m_Shader.write("uExposure", exposure);
        m_Shader.write("uFilmic", color.toneMapper == ToneMapper::Filmic ? 1 : 0);
        m_Shader.write("uGain", color.gain);
        m_Shader.write("uContrast", color.contrast);
        m_Shader.write("uSaturation", color.saturation);
        source.bindColorTexture(0);

        glBindVertexArray(m_VertexArray);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindVertexArray(0);

        ShaderProgram::deactivate();
    }

}