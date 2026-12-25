#include <mage/gfx/GpuCubemap.h>
#include <mage/core/Log.h>

#include <glad/glad.h>

#include <utility>

namespace mage {
    namespace {
        struct FaceUploadTarget {
            CubemapFace face;
            GLenum target;
        };

        constexpr FaceUploadTarget faceUploadTargets[] = {
            { CubemapFace::PositiveX, GL_TEXTURE_CUBE_MAP_POSITIVE_X },
            { CubemapFace::NegativeX, GL_TEXTURE_CUBE_MAP_NEGATIVE_X },
            { CubemapFace::PositiveY, GL_TEXTURE_CUBE_MAP_POSITIVE_Y },
            { CubemapFace::NegativeY, GL_TEXTURE_CUBE_MAP_NEGATIVE_Y },
            { CubemapFace::PositiveZ, GL_TEXTURE_CUBE_MAP_POSITIVE_Z },
            { CubemapFace::NegativeZ, GL_TEXTURE_CUBE_MAP_NEGATIVE_Z }
        };
    }

    GpuCubemap::GpuCubemap(const CubemapData& data) {
        if (!data.isValid()) {
            Log::error("Invalid cubemap upload data");
            return;
        }

        if (glGetError() != GL_NO_ERROR) {
            Log::error("OpenGL error pending before cubemap upload");
            return;
        }

        GLint maximumSize = 0;

        glGetIntegerv(GL_MAX_CUBE_MAP_TEXTURE_SIZE, &maximumSize);

        if (maximumSize <= 0 || data.faceSize() > maximumSize) {
            Log::error("Cubemap exceeds supported dimensions");
            return;
        }

        GLint previousTexture = 0;
        GLint previousAlignment = 0;

        glGetIntegerv(GL_TEXTURE_BINDING_CUBE_MAP, &previousTexture);
        glGetIntegerv(GL_UNPACK_ALIGNMENT, &previousAlignment);

        glGenTextures(1, &m_Texture);

        if (m_Texture == 0) {
            Log::error("Cannot allocate GPU cubemap");
            return;
        }

        glBindTexture(GL_TEXTURE_CUBE_MAP, m_Texture);

        const int faceSize = data.faceSize();
        const GLint internalFormat = data.encoding() == TextureEncoding::SRGB ? GL_SRGB8_ALPHA8 : GL_RGBA8;

        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

        for (const auto& upload : faceUploadTargets) {
            const TextureData& face = data.face(upload.face);

            glTexImage2D(upload.target, 0, internalFormat, faceSize, faceSize, 0, GL_RGBA, GL_UNSIGNED_BYTE, face.pixels.data());
        }

        struct SamplingParameter {
            GLenum name;
            GLint value;
        };

        constexpr SamplingParameter sampling[] = {
            { GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE },
            { GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE },
            { GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE },
            { GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR },
            { GL_TEXTURE_MAG_FILTER, GL_LINEAR }
        };

        for (const auto& parameter : sampling) {
            glTexParameteri(GL_TEXTURE_CUBE_MAP, parameter.name, parameter.value);
        }

        glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
        glPixelStorei(GL_UNPACK_ALIGNMENT, previousAlignment);
        glBindTexture(GL_TEXTURE_CUBE_MAP, static_cast<GLuint>(previousTexture));

        const GLenum uploadError = glGetError();

        if (uploadError != GL_NO_ERROR) {
            release();

            Log::error("GPU cubemap upload failed: ", uploadError);

            return;
        }

        m_FaceSize = faceSize;
        m_Encoding = data.encoding();
    }

    void GpuCubemap::release() noexcept {
        if (m_Texture != 0) {
            glDeleteTextures(1, &m_Texture);
        }

        m_Texture = 0;
        m_FaceSize = 0;
        m_Encoding = TextureEncoding::Linear;
    }

    GpuCubemap::~GpuCubemap() {
        release();
    }

    void GpuCubemap::takeOwnership(GpuCubemap& other) noexcept {
        m_Texture = std::exchange(other.m_Texture, 0u);
        m_FaceSize = std::exchange(other.m_FaceSize, 0);
        m_Encoding = std::exchange(other.m_Encoding, TextureEncoding::Linear);
    }

    GpuCubemap::GpuCubemap(GpuCubemap&& other) noexcept {
        takeOwnership(other);
    }

    GpuCubemap& GpuCubemap::operator=(GpuCubemap&& other) noexcept {
        if (this != &other) {
            release();
            takeOwnership(other);
        }

        return *this;
    }

    bool GpuCubemap::isValid() const {
        return m_Texture != 0;
    }

    int GpuCubemap::getFaceSize() const {
        return m_FaceSize;
    }

    TextureEncoding GpuCubemap::getEncoding() const {
        return m_Encoding;
    }

    void GpuCubemap::bindToUnit(unsigned int unit) const {
        constexpr unsigned int supportedUnits = 16;

        if (!isValid() || unit >= supportedUnits) {
            Log::error("Invalid cubemap binding request");
            return;
        }

        glActiveTexture(GL_TEXTURE0 + unit);
        glBindTexture(GL_TEXTURE_CUBE_MAP, m_Texture);
    }
}