#include <mage/gfx/EnvironmentBaker.h>
#include <mage/gfx/ShaderProgram.h>
#include <mage/core/Log.h>
#include <glad/glad.h>
#include <cmath>

namespace mage::gfx {
    namespace {
        constexpr const char* captureVertex = R"GLSL(#version 330 core
out vec2 faceXY;
void main() {
    vec2 p = vec2(gl_VertexID == 1 ? 3.0 : -1.0,
                  gl_VertexID == 2 ? 3.0 : -1.0);
    faceXY = p;
    gl_Position = vec4(p, 0.0, 1.0);
}
)GLSL";

        constexpr const char* captureFragment = R"GLSL(#version 330 core
in vec2 faceXY;
out vec4 color;
uniform sampler2D uPanorama;
uniform int uFace;

vec3 faceRay(int face, vec2 p) {
    if (face == 0) return vec3( 1.0, -p.y, -p.x);
    if (face == 1) return vec3(-1.0, -p.y,  p.x);
    if (face == 2) return vec3( p.x,  1.0,  p.y);
    if (face == 3) return vec3( p.x, -1.0, -p.y);
    if (face == 4) return vec3( p.x, -p.y,  1.0);
    return vec3(-p.x, -p.y, -1.0);
}

void main() {
    vec3 d = normalize(faceRay(uFace, faceXY));
    float longitude = dot(d.xz, d.xz) > 0.0 ? atan(d.z, d.x) : 0.0;
    vec2 uv = vec2(0.5 + longitude / 6.28318530718,
                   0.5 - asin(clamp(d.y, -1.0, 1.0)) / 3.14159265359);
    color = vec4(textureLod(uPanorama, uv, 0.0).rgb, 1.0);
}
)GLSL";

        struct CaptureScope {
            GLint viewport[4]{};
            GLint drawFbo{}, program{}, vao{}, active{}, tex2D{}, cube{}, unpack{};
            GLuint panorama{}, framebuffer{}, triangle{};

            CaptureScope() {
                glGetIntegerv(GL_VIEWPORT, viewport);
                glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFbo);
                glGetIntegerv(GL_CURRENT_PROGRAM, &program);
                glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
                glGetIntegerv(GL_UNPACK_ALIGNMENT, &unpack);
                glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
                glActiveTexture(GL_TEXTURE0);
                glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex2D);
                glGetIntegerv(GL_TEXTURE_BINDING_CUBE_MAP, &cube);
            }

            ~CaptureScope() {
                glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(drawFbo));
                glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
                glBindVertexArray(static_cast<GLuint>(vao));
                glUseProgram(static_cast<GLuint>(program));
                glPixelStorei(GL_UNPACK_ALIGNMENT, unpack);
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(tex2D));
                glBindTexture(GL_TEXTURE_CUBE_MAP, static_cast<GLuint>(cube));
                glActiveTexture(static_cast<GLenum>(active));
                glDeleteFramebuffers(1, &framebuffer);
                glDeleteVertexArrays(1, &triangle);
                glDeleteTextures(1, &panorama);
            }

            CaptureScope(const CaptureScope&) = delete;
            CaptureScope& operator=(const CaptureScope&) = delete;
        };
    }

    GpuCubemap EnvironmentBaker::capture(const HdrImageData& image, int size,
        GlState& state) {
        GLint max2D = 0, maxCube = 0;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &max2D);
        glGetIntegerv(GL_MAX_CUBE_MAP_TEXTURE_SIZE, &maxCube);
        if (!image.isValid() || image.width > max2D || image.height > max2D ||
            size <= 0 || size > maxCube || size > 2048 || glGetError() != GL_NO_ERROR) {
            Log::error("Invalid HDR capture dimensions or pending GL error");
            return {};
        }
        for (float x : image.rgb) {
            if (!std::isfinite(x) || x < 0.0f || x > 65504.0f) {
                Log::error("HDR input outside RGB16F range");
                return {};
            }
        }

        GpuCubemap result;
        CaptureScope scope;
        auto shader = ShaderProgram::fromSources(captureVertex, captureFragment);
        if (!shader.isValid()) {
            Log::error("HDR capture shader failed");
            return {};
        }

        glGenTextures(1, &scope.panorama);
        glGenTextures(1, &result.m_Texture);
        glGenFramebuffers(1, &scope.framebuffer);
        glGenVertexArrays(1, &scope.triangle);
        if (!scope.panorama || !result.m_Texture || !scope.framebuffer || !scope.triangle) {
            Log::error("HDR capture object allocation failed");
            return {};
        }

        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glBindTexture(GL_TEXTURE_2D, scope.panorama);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB32F, image.width, image.height,
            0, GL_RGB, GL_FLOAT, image.rgb.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        glBindTexture(GL_TEXTURE_CUBE_MAP, result.m_Texture);
        for (int face = 0; face < 6; ++face) {
            glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, 0, GL_RGB16F,
                size, size, 0, GL_RGB, GL_FLOAT, nullptr);
        }
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        if (glGetError() != GL_NO_ERROR) {
            Log::error("HDR texture upload or face allocation failed");
            return {};
        }

        RenderState captureState{};
        captureState.depthTest = false;
        captureState.depthWrite = false;
        captureState.cull = CullMode::None;
        state.apply(captureState);
        state.setWireframe(false);
        state.setAlphaToCoverage(false);

        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, scope.framebuffer);
        glDrawBuffer(GL_COLOR_ATTACHMENT0);
        glViewport(0, 0, size, size);
        glBindVertexArray(scope.triangle);
        shader.activate();
        shader.write("uPanorama", 0);
        for (int face = 0; face < 6; ++face) {
            glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, result.m_Texture, 0);
            if (glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
                Log::error("Incomplete HDR framebuffer at face ", face);
                return {};
            }
            shader.write("uFace", face);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            if (glGetError() != GL_NO_ERROR) {
                Log::error("Failed HDR capture at face ", face);
                return {};
            }
        }

        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(scope.drawFbo));
        glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
        if (glGetError() != GL_NO_ERROR) {
            Log::error("HDR mip generation failed");
            return {};
        }
        result.m_FaceSize = size;
        result.m_Encoding = TextureEncoding::Linear;
        return result;
    }
}