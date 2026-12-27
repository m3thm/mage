#include <mage/gfx/SkyboxRenderer.h>
#include <mage/core/Log.h>

#include <glad/glad.h>

#include <cstddef>

namespace mage::gfx {

    namespace {

        constexpr const char* skyboxVertexSource = R"GLSL(
#version 330 core

layout(location = 0) in vec3 vertexPosition;

uniform mat4 uViewProjection;

out vec3 skyDirection;

void main() {
    skyDirection = vertexPosition;

    vec4 clipPosition = uViewProjection * vec4(vertexPosition, 1.0);

    // Keep the projected x/y, but pin clip-space z to w so depth becomes 1.0.
    gl_Position = clipPosition.xyww;
}
)GLSL";

        constexpr const char* skyboxFragmentSource = R"GLSL(
#version 330 core

uniform samplerCube uSkyboxMap;
uniform float uPreviewLod;

in vec3 skyDirection;

out vec4 fragmentColor;

void main() {
    vec3 direction = normalize(skyDirection);

    vec3 radiance = uPreviewLod < 0.0
        ? texture(uSkyboxMap, direction).rgb
        : textureLod(uSkyboxMap, direction, uPreviewLod).rgb;
    fragmentColor = vec4(radiance, 1.0);
}
)GLSL";

        // Unit cube with inward-facing winding so the inside is visible with back-face culling.
        constexpr float skyboxVertices[] = {
            -1.0f,  1.0f, -1.0f,
            -1.0f, -1.0f, -1.0f,
             1.0f, -1.0f, -1.0f,
             1.0f, -1.0f, -1.0f,
             1.0f,  1.0f, -1.0f,
            -1.0f,  1.0f, -1.0f,

            -1.0f, -1.0f,  1.0f,
            -1.0f, -1.0f, -1.0f,
            -1.0f,  1.0f, -1.0f,
            -1.0f,  1.0f, -1.0f,
            -1.0f,  1.0f,  1.0f,
            -1.0f, -1.0f,  1.0f,

             1.0f, -1.0f, -1.0f,
             1.0f, -1.0f,  1.0f,
             1.0f,  1.0f,  1.0f,
             1.0f,  1.0f,  1.0f,
             1.0f,  1.0f, -1.0f,
             1.0f, -1.0f, -1.0f,

            -1.0f, -1.0f,  1.0f,
            -1.0f,  1.0f,  1.0f,
             1.0f,  1.0f,  1.0f,
             1.0f,  1.0f,  1.0f,
             1.0f, -1.0f,  1.0f,
            -1.0f, -1.0f,  1.0f,

            -1.0f,  1.0f, -1.0f,
             1.0f,  1.0f, -1.0f,
             1.0f,  1.0f,  1.0f,
             1.0f,  1.0f,  1.0f,
            -1.0f,  1.0f,  1.0f,
            -1.0f,  1.0f, -1.0f,

            -1.0f, -1.0f, -1.0f,
            -1.0f, -1.0f,  1.0f,
             1.0f, -1.0f, -1.0f,
             1.0f, -1.0f, -1.0f,
            -1.0f, -1.0f,  1.0f,
             1.0f, -1.0f,  1.0f
        };

        constexpr GLsizei skyboxVertexCount = 36;

        static_assert(
            sizeof(skyboxVertices) / sizeof(skyboxVertices[0]) ==
            static_cast<std::size_t>(skyboxVertexCount) * 3,
            "Skybox geometry must contain 36 position vertices"
            );

    }

    SkyboxRenderer::~SkyboxRenderer() {
        shutdown();
    }

    bool SkyboxRenderer::init() {
        if (m_Initialized) {
            Log::error("Skybox renderer is already initialized");
            return false;
        }

        m_Shader = ShaderProgram::fromSources(skyboxVertexSource, skyboxFragmentSource);

        if (!m_Shader.isValid()) {
            Log::error("Failed to create skybox shader");
            return false;
        }

        if (glGetError() != GL_NO_ERROR) {
            Log::error("OpenGL error pending before skybox renderer initialization");
            release();
            return false;
        }

        glGenVertexArrays(1, &m_VertexArray);
        glGenBuffers(1, &m_VertexBuffer);

        if (m_VertexArray == 0 || m_VertexBuffer == 0) {
            Log::error("Could not allocate skybox cube geometry");
            release();
            return false;
        }

        glBindVertexArray(m_VertexArray);
        glBindBuffer(GL_ARRAY_BUFFER, m_VertexBuffer);

        glBufferData(GL_ARRAY_BUFFER, sizeof(skyboxVertices), skyboxVertices, GL_STATIC_DRAW);

        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);

        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);

        m_Shader.activate();
        m_Shader.write("uSkyboxMap", 0);
        ShaderProgram::deactivate();

        if (glGetError() != GL_NO_ERROR) {
            Log::error("Skybox renderer initialization failed");
            release();
            return false;
        }

        m_Initialized = true;

        return true;
    }

    void SkyboxRenderer::shutdown() noexcept {
        release();
    }

    void SkyboxRenderer::release() noexcept {
        if (m_VertexBuffer != 0) {
            glDeleteBuffers(1, &m_VertexBuffer);
            m_VertexBuffer = 0;
        }

        if (m_VertexArray != 0) {
            glDeleteVertexArrays(1, &m_VertexArray);
            m_VertexArray = 0;
        }

        m_Shader = ShaderProgram{};
        m_Initialized = false;
    }

    void SkyboxRenderer::draw(const GpuCubemap& cubemap,
        const glm::mat4& viewProjection, float previewLod) {
        if (!m_Initialized || !cubemap.isValid()) {
            Log::error("Cannot draw skybox");
            return;
        }

        m_Shader.activate();
        m_Shader.write("uViewProjection", viewProjection);
        m_Shader.write("uPreviewLod", previewLod);
        cubemap.bindToUnit(0);

        glBindVertexArray(m_VertexArray);
        glDrawArrays(GL_TRIANGLES, 0, skyboxVertexCount);
        glBindVertexArray(0);
        ShaderProgram::deactivate();
    }

}