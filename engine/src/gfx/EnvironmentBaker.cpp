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

        constexpr const char* convolutionFragment = R"GLSL(#version 330 core
in vec2 faceXY;
out vec4 color;
uniform samplerCube uEnvironment;
uniform int uFace;
uniform float uRoughness;
uniform float uBaseLod;

uniform bool uSpecular;

const float PI = 3.14159265359;
const uint sampleCount = 1024u;

vec3 faceRay(int face, vec2 p) {
    if (face == 0) return vec3( 1.0, -p.y, -p.x);
    if (face == 1) return vec3(-1.0, -p.y,  p.x);
    if (face == 2) return vec3( p.x,  1.0,  p.y);
    if (face == 3) return vec3( p.x, -1.0, -p.y);
    if (face == 4) return vec3( p.x, -p.y,  1.0);
    return vec3(-p.x, -p.y, -1.0);
}

float radicalInverseVdC(uint bits) {
    bits = (bits << 16u) | (bits >> 16u);
    bits = ((bits & 0x55555555u) << 1u) | ((bits & 0xAAAAAAAAu) >> 1u);
    bits = ((bits & 0x33333333u) << 2u) | ((bits & 0xCCCCCCCCu) >> 2u);
    bits = ((bits & 0x0F0F0F0Fu) << 4u) | ((bits & 0xF0F0F0F0u) >> 4u);
    bits = ((bits & 0x00FF00FFu) << 8u) | ((bits & 0xFF00FF00u) >> 8u);
    return float(bits) * 2.3283064365386963e-10;
}

vec2 hammersley(uint i) {
    return vec2(float(i) / float(sampleCount), radicalInverseVdC(i));
}

vec3 importanceSampleGGX(vec2 xi, float alpha2) {
    float phi = 2.0 * PI * xi.x;
    float c = sqrt((1.0 - xi.y) / (1.0 + (alpha2 - 1.0) * xi.y));
    float s = sqrt(max(0.0, 1.0 - c * c));
    return vec3(s * cos(phi), s * sin(phi), c);
}

// Preserve narrow highlights without a dense integration over all six faces.
vec3 filterGlossy(vec3 N) {
    vec3 axis = abs(N.y) < 0.999 ? vec3(0,1,0) : vec3(1,0,0);
    vec3 T = normalize(cross(axis, N));
    mat3 basis = mat3(T, cross(N, T), N);
    float resolution = float(textureSize(uEnvironment, 0).x);
    float texelArea = 4.0 * PI / (6.0 * resolution * resolution);
    float alpha = uRoughness * uRoughness;
    float alpha2 = alpha * alpha;
    vec3 sum = vec3(0.0);
    float weight = 0.0;
    for (uint i = 0u; i < sampleCount; ++i) {
        vec3 localH = importanceSampleGGX(hammersley(i), alpha2);
        vec3 H = basis * localH;
        vec3 L = reflect(-N, H);
        float nl = max(dot(N, L), 0.0);
        if (nl <= 0.0) continue;

        float nh = localH.z;
        float d = 1.0 + (alpha2 - 1.0) * nh * nh;
        float D = alpha2 / (PI * d * d);
        float pdf = max(0.25 * D, 1e-7);
        float sampleArea = 1.0 / (float(sampleCount) * pdf);
        float lod = max(0.0, 0.5 * log2(sampleArea / texelArea));
        // Widen each sample by one mip to suppress aliasing from HDR peaks.
        sum += textureLod(uEnvironment, L, lod + 1.0).rgb * nl;
        weight += nl;
    }
    return sum / max(weight, 1e-6);
}

void main() {
    vec3 N = normalize(faceRay(uFace, faceXY));
    if (uSpecular && uRoughness <= 0.0) {
        color = vec4(textureLod(uEnvironment, N, uBaseLod).rgb, 1.0);
        return;
    }

    if (uSpecular && uRoughness < 0.5) {
        color = vec4(filterGlossy(N), 1.0);
        return;
    }

    // Keep bright HDR texels at fixed directions as N changes. Integrate
    // a reduced source mip, accounting for the cubemap projection.
    int size = textureSize(uEnvironment, 0).x;
    int level = 0;
    while (size > 32) {
        size >>= 1;
        ++level;
    }
    float alpha = uRoughness * uRoughness;
    float alpha2 = alpha * alpha;
    vec3 sum = vec3(0.0);
    float weight = 0.0;
    for (int face = 0; face < 6; ++face) {
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                vec2 p = (vec2(x, y) + 0.5) * (2.0 / float(size)) - 1.0;
                vec3 ray = faceRay(face, p);
                float invLen = inversesqrt(dot(ray, ray));
                vec3 L = ray * invLen;
                float nl = dot(N, L);
                if (nl <= 0.0) continue;
                float w = nl * invLen * invLen * invLen;
                if (uSpecular) {
                    // V = N, so (N.H)^2 = (1 + N.L)/2. Constant factors
                    // in the GGX distribution cancel in the weighted mean.
                    float d = 1.0 + (alpha2 - 1.0) * (0.5 + 0.5 * nl);
                    w /= d * d;
                }
                sum += textureLod(uEnvironment, L, float(level)).rgb * w;
                weight += w;
            }
        }
    }
    color = vec4(sum / max(weight, 1e-6), 1.0);
}
)GLSL";

        constexpr const char* brdfFragment = R"GLSL(#version 330 core
in vec2 faceXY;
layout(location = 0) out vec2 integrated;
const float PI = 3.14159265359;
const uint sampleCount = 1024u;

float radicalInverseVdC(uint bits) {
    bits = (bits << 16u) | (bits >> 16u);
    bits = ((bits & 0x55555555u) << 1u) | ((bits & 0xAAAAAAAAu) >> 1u);
    bits = ((bits & 0x33333333u) << 2u) | ((bits & 0xCCCCCCCCu) >> 2u);
    bits = ((bits & 0x0F0F0F0Fu) << 4u) | ((bits & 0xF0F0F0F0u) >> 4u);
    bits = ((bits & 0x00FF00FFu) << 8u) | ((bits & 0xFF00FF00u) >> 8u);
    return float(bits) * 2.3283064365386963e-10;
}

vec2 hammersley(uint i) {
    return vec2(float(i) / float(sampleCount), radicalInverseVdC(i));
}

vec3 importanceSampleGGX(vec2 xi, float alpha2) {
    float phi = 2.0 * PI * xi.x;
    float c = sqrt((1.0 - xi.y) / (1.0 + (alpha2 - 1.0) * xi.y));
    float s = sqrt(max(0.0, 1.0 - c * c));
    return vec3(s * cos(phi), s * sin(phi), c);
}

float geometryIBL(float nx, float k) {
    return nx / max(nx * (1.0 - k) + k, 1e-7);
}

void main() {
    vec2 uv = faceXY * 0.5 + 0.5;
    float nv = clamp(uv.x, 1e-5, 1.0);
    float roughness = clamp(uv.y, 0.0, 1.0);
    float alpha = roughness * roughness;
    float k = alpha * 0.5;
    vec3 V = vec3(sqrt(max(0.0, 1.0 - nv * nv)), 0.0, nv);
    float gv = geometryIBL(nv, k);
    vec2 sum = vec2(0.0);

    for (uint i = 0u; i < sampleCount; ++i) {
        vec3 H = importanceSampleGGX(hammersley(i), alpha * alpha);
        float vh = clamp(dot(V, H), 0.0, 1.0);
        float nl = 2.0 * vh * H.z - nv;
        if (nl <= 0.0) continue;
        float G = gv * geometryIBL(nl, k);
        float vis = G * vh / max(H.z * nv, 1e-7);
        float fc = pow(1.0 - vh, 5.0);
        sum += vec2(1.0 - fc, fc) * vis;
    }
    integrated = sum / float(sampleCount);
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

    GpuTexture EnvironmentBaker::integrateBrdf(GlState& state) {
        constexpr int side = 512;
        if (glGetError() != GL_NO_ERROR) {
            Log::error("Pending GL error before BRDF integration");
            return {};
        }

        GpuTexture result;
        CaptureScope scope;
        auto shader = ShaderProgram::fromSources(captureVertex, brdfFragment);
        if (!shader.isValid()) {
            Log::error("BRDF integration shader failed");
            return {};
        }

        glGenTextures(1, &result.m_Texture);
        glGenFramebuffers(1, &scope.framebuffer);
        glGenVertexArrays(1, &scope.triangle);
        if (!result.m_Texture || !scope.framebuffer || !scope.triangle) {
            Log::error("BRDF integration object allocation failed");
            return {};
        }

        glBindTexture(GL_TEXTURE_2D, result.m_Texture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RG16F, side, side, 0, GL_RG, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);

        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, scope.framebuffer);
        glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
            GL_TEXTURE_2D, result.m_Texture, 0);
        glDrawBuffer(GL_COLOR_ATTACHMENT0);
        if (glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE ||
            glGetError() != GL_NO_ERROR) {
            Log::error("BRDF integration framebuffer failed");
            return {};
        }

        RenderState bakeState{};
        bakeState.depthTest = false;
        bakeState.depthWrite = false;
        bakeState.cull = CullMode::None;
        state.apply(bakeState);
        state.setWireframe(false);
        state.setAlphaToCoverage(false);

        glViewport(0, 0, side, side);
        glBindVertexArray(scope.triangle);
        shader.activate();
        glDrawArrays(GL_TRIANGLES, 0, 3);
        if (glGetError() != GL_NO_ERROR) {
            Log::error("BRDF integration draw failed");
            return {};
        }

        result.m_Width = side;
        result.m_Height = side;
        result.m_Encoding = TextureEncoding::Linear;
        return result;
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

        return bake(&image, nullptr, size, state, Output::Environment);
    }

    GpuCubemap EnvironmentBaker::irradiance(const GpuCubemap& source, GlState& state) {
        if (!source.isValid() || glGetError() != GL_NO_ERROR) {
            Log::error("Invalid irradiance source or pending GL error");
            return {};
        }
        return bake(nullptr, &source, 32, state, Output::Irradiance);
    }

    GpuCubemap EnvironmentBaker::prefilter(const GpuCubemap& source, GlState& state) {
        if (!source.isValid() || source.getFaceSize() <= 0 || glGetError() != GL_NO_ERROR) {
            Log::error("Invalid prefilter source or pending GL error");
            return {};
        }
        return bake(nullptr, &source, 128, state, Output::Prefilter);
    }

    GpuCubemap EnvironmentBaker::bake(const HdrImageData* panorama,
        const GpuCubemap* source, int size, GlState& state, Output output) {
        const bool specular = output == Output::Prefilter;
        const int levels = specular ? 5 : 1;
        GpuCubemap result;
        CaptureScope scope;
        auto shader = ShaderProgram::fromSources(captureVertex,
            source ? convolutionFragment : captureFragment);
        if (!shader.isValid()) {
            Log::error("HDR capture shader failed");
            return {};
        }

        if (panorama) glGenTextures(1, &scope.panorama);
        glGenTextures(1, &result.m_Texture);
        glGenFramebuffers(1, &scope.framebuffer);
        glGenVertexArrays(1, &scope.triangle);
        if ((panorama && !scope.panorama) || !result.m_Texture || !scope.framebuffer || !scope.triangle) {
            Log::error("HDR capture object allocation failed");
            return {};
        }

        if (panorama) {
            const auto& image = *panorama;
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glBindTexture(GL_TEXTURE_2D, scope.panorama);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB32F, image.width, image.height,
                0, GL_RGB, GL_FLOAT, image.rgb.data());
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        }

        glBindTexture(GL_TEXTURE_CUBE_MAP, result.m_Texture);
        for (int mip = 0; mip < levels; ++mip) {
            const int side = size >> mip;
            for (int face = 0; face < 6; ++face) {
                glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, mip, GL_RGB16F,
                    side, side, 0, GL_RGB, GL_FLOAT, nullptr);
            }
        }
        if (source) {
            glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAX_LEVEL, levels - 1);
        }
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER,
            output == Output::Irradiance ? GL_LINEAR : GL_LINEAR_MIPMAP_LINEAR);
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
        glBindVertexArray(scope.triangle);
        shader.activate();
        if (source) {
            // The FBO references result by name. Sample only the input cube.
            source->bindToUnit(0);
            shader.write("uEnvironment", 0);
            shader.write("uSpecular", specular ? 1 : 0);
            if (specular) {
                const float ratio = static_cast<float>(source->getFaceSize()) /
                    static_cast<float>(size);
                shader.write("uBaseLod", ratio > 1.0f ? std::log2(ratio) : 0.0f);
            }
        }
        else {
            shader.write("uPanorama", 0);
        }
        for (int mip = 0; mip < levels; ++mip) {
            const int side = size >> mip;
            glViewport(0, 0, side, side);
            if (specular) {
                shader.write("uRoughness", static_cast<float>(mip) /
                    static_cast<float>(levels - 1));
            }
            for (int face = 0; face < 6; ++face) {
                glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                    GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, result.m_Texture, mip);
                if (glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
                    Log::error("Incomplete cube target at mip ", mip, ", face ", face);
                    return {};
                }
                shader.write("uFace", face);
                glDrawArrays(GL_TRIANGLES, 0, 3);
                if (glGetError() != GL_NO_ERROR) {
                    Log::error("Cube bake failed at mip ", mip, ", face ", face);
                    return {};
                }
            }
        }

        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(scope.drawFbo));
        if (output == Output::Environment) glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
        if (glGetError() != GL_NO_ERROR) {
            Log::error("HDR mip generation failed");
            return {};
        }
        result.m_FaceSize = size;
        result.m_Encoding = TextureEncoding::Linear;
        return result;
    }
}