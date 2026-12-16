#include <mage/gfx/GpuTexture.h>
#include <mage/core/Log.h>

#include <glad/glad.h>

#include <utility>

namespace mage {
    GpuTexture::GpuTexture(const TextureData& data) {
        if (!data.isValid()) {
            Log::error("Invalid texture upload data");
            return;
        }

        if (glGetError() != GL_NO_ERROR) {
            Log::error("OpenGL error pending before texture upload");
            return;
        }

        GLint maximumSize = 0;

        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maximumSize);

        if (data.width > maximumSize || data.height > maximumSize) {
            Log::error("Texture exceeds supported dimensions");
            return;
        }

        GLint previousTexture = 0;
        GLint previousAlignment = 0;

        glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
        glGetIntegerv(GL_UNPACK_ALIGNMENT, &previousAlignment);

        glGenTextures(1, &m_Texture);

        if (m_Texture == 0) {
            Log::error("Cannot allocate GPU texture");
            return;
        }

        glBindTexture(GL_TEXTURE_2D, m_Texture);

        const GLint storageFormat = data.encoding == TextureEncoding::SRGB ? GL_SRGB8_ALPHA8 : GL_RGBA8;

        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, storageFormat, data.width, data.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data.pixels.data());

        struct SamplingParameter {
            GLenum name;
            GLint value;
        };

        constexpr SamplingParameter sampling[] = {
            { GL_TEXTURE_WRAP_S, GL_REPEAT },
            { GL_TEXTURE_WRAP_T, GL_REPEAT },
            { GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR },
            { GL_TEXTURE_MAG_FILTER, GL_LINEAR }
        };

        for (const auto& parameter : sampling) {
            glTexParameteri(GL_TEXTURE_2D, parameter.name, parameter.value);
        }

        glGenerateMipmap(GL_TEXTURE_2D);
        glPixelStorei(GL_UNPACK_ALIGNMENT, previousAlignment);
        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previousTexture));

        const GLenum uploadError = glGetError();

        if (uploadError != GL_NO_ERROR) {
            release();

            Log::error("GPU texture upload failed: ", uploadError);

            return;
        }

        m_Width = data.width;
        m_Height = data.height;
        m_Encoding = data.encoding;
    }

    void GpuTexture::release() noexcept {
        if (m_Texture != 0) {
            glDeleteTextures(1, &m_Texture);
        }

        m_Texture = 0;
        m_Width = 0;
        m_Height = 0;
        m_Encoding = TextureEncoding::Linear;
    }

    GpuTexture::~GpuTexture() {
        release();
    }

    void GpuTexture::takeOwnership(GpuTexture& other) noexcept {
        m_Texture = std::exchange(other.m_Texture, 0u);

        m_Width = std::exchange(other.m_Width, 0);
        m_Height = std::exchange(other.m_Height, 0);

        m_Encoding = std::exchange(other.m_Encoding, TextureEncoding::Linear);
    }

    GpuTexture::GpuTexture(GpuTexture&& other) noexcept {
        takeOwnership(other);
    }

    GpuTexture& GpuTexture::operator=(GpuTexture&& other) noexcept {
        if (this != &other) {
            release();
            takeOwnership(other);
        }

        return *this;
    }

    bool GpuTexture::isValid() const {
        return m_Texture != 0;
    }

    int GpuTexture::getWidth() const {
        return m_Width;
    }

    int GpuTexture::getHeight() const {
        return m_Height;
    }

    TextureEncoding GpuTexture::getEncoding() const {
        return m_Encoding;
    }

    void GpuTexture::bindToUnit(unsigned int unit) const {
        constexpr unsigned int supportedUnits = 16;

        if (!isValid() || unit >= supportedUnits) {
            Log::error("Invalid texture binding request");
            return;
        }

        glActiveTexture(GL_TEXTURE0 + unit);
        glBindTexture(GL_TEXTURE_2D, m_Texture);
    }
}