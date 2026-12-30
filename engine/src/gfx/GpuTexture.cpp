#include <mage/gfx/GpuTexture.h>
#include <mage/core/Log.h>
#include <mage/core/ModelData.h>
#include <mage/core/MaskMips.h>

#include <glad/glad.h>

#include <utility>
#include <cstring>

namespace mage {
    namespace {
        // GLAD targets 3.3. EXT, ARB and core 4.6 share these tokens.
        constexpr GLenum textureAnisotropy = 0x84FE;
        constexpr GLenum maxTextureAnisotropy = 0x84FF;

        GLint wrapMode(ModelWrap value) {
            switch (value) {
            case ModelWrap::Repeat: return GL_REPEAT;
            case ModelWrap::MirroredRepeat: return GL_MIRRORED_REPEAT;
            case ModelWrap::ClampToEdge: return GL_CLAMP_TO_EDGE;
            }
            return 0;
        }

        GLint filterMode(ModelFilter value, bool magnification) {
            switch (value) {
            case ModelFilter::Unspecified: return magnification ? GL_LINEAR : GL_LINEAR_MIPMAP_LINEAR;
            case ModelFilter::Nearest: return GL_NEAREST;
            case ModelFilter::Linear: return GL_LINEAR;
            default: break;
            }
            if (magnification) {
                return 0;
            }
            switch (value) {
            case ModelFilter::NearestMipNearest: return GL_NEAREST_MIPMAP_NEAREST;
            case ModelFilter::LinearMipNearest: return GL_LINEAR_MIPMAP_NEAREST;
            case ModelFilter::NearestMipLinear: return GL_NEAREST_MIPMAP_LINEAR;
            case ModelFilter::LinearMipLinear: return GL_LINEAR_MIPMAP_LINEAR;
            default: return 0;
            }
        }
    }

    float GpuTexture::anisotropyLimit() {
        GLint major = 0, minor = 0, count = 0;
        glGetIntegerv(GL_MAJOR_VERSION, &major);
        glGetIntegerv(GL_MINOR_VERSION, &minor);
        bool supported = major > 4 || (major == 4 && minor >= 6);
        glGetIntegerv(GL_NUM_EXTENSIONS, &count);
        for (GLint i = 0; !supported && i < count; ++i) {
            const auto* ext = reinterpret_cast<const char*>(glGetStringi(GL_EXTENSIONS, i));
            supported = ext && (std::strcmp(ext, "GL_EXT_texture_filter_anisotropic") == 0 ||
                std::strcmp(ext, "GL_ARB_texture_filter_anisotropic") == 0);
        }
        GLfloat limit = 1.0f;
        if (supported) glGetFloatv(maxTextureAnisotropy, &limit);
        return limit;
    }

    void GpuTexture::setAnisotropy(float level) {
        if (!m_Filterable || !m_Texture) return;
        GLint previous = 0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous);
        glBindTexture(GL_TEXTURE_2D, m_Texture);
        glTexParameterf(GL_TEXTURE_2D, textureAnisotropy, level);
        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previous));
    }

    GpuTexture::GpuTexture(const TextureData& data) {
        upload(data.width, data.height, data.pixels, data.encoding, {}, {});
    }

    GpuTexture::GpuTexture(const ModelImage& image, TextureEncoding encoding, const ModelSampler& sampler, int threshold) {
        // Prepare CPU levels before acquiring any OpenGL resources.
        const bool mipmapped = sampler.minFilter != ModelFilter::Linear &&
            sampler.minFilter != ModelFilter::Nearest;
        const bool linear = sampler.minFilter != ModelFilter::NearestMipNearest &&
            sampler.minFilter != ModelFilter::NearestMipLinear;
        const auto levels = mipmapped && threshold > 0 && threshold < 256
            ? maskMipChain(image, threshold, linear) : std::vector<ModelImage>{};
        upload(image.width, image.height, image.pixels, encoding, sampler, levels);
    }

    void GpuTexture::upload(int width, int height, const std::vector<std::uint8_t>& pixels,
        TextureEncoding encoding, const ModelSampler& sampler, const std::vector<ModelImage>& levels) {
        const GLint s = wrapMode(sampler.wrapS);
        const GLint t = wrapMode(sampler.wrapT);
        const GLint minFilter = filterMode(sampler.minFilter, false);
        const GLint magFilter = filterMode(sampler.magFilter, true);
        if (!s || !t || !minFilter || !magFilter || pixels.empty() ||
            pixels.size() != TextureData::byteCountFor(width, height) ||
            (encoding != TextureEncoding::Linear && encoding != TextureEncoding::SRGB)) {
            Log::error("Invalid texture data or sampler");
            return;
        }

        if (glGetError() != GL_NO_ERROR) {
            Log::error("OpenGL error pending before texture upload");
            return;
        }

        GLint maximumSize = 0;

        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maximumSize);

        if (width > maximumSize || height > maximumSize) {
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

        const GLint storageFormat = encoding == TextureEncoding::SRGB ? GL_SRGB8_ALPHA8 : GL_RGBA8;

        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, storageFormat, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, s);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, t);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, minFilter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, magFilter);
        if (!levels.empty()) {
            int level = 1;
            for (const auto& mip : levels) {
                glTexImage2D(GL_TEXTURE_2D, level++, storageFormat, mip.width, mip.height,
                    0, GL_RGBA, GL_UNSIGNED_BYTE, mip.pixels.data());
            }
        } else if (minFilter != GL_NEAREST && minFilter != GL_LINEAR) {
            glGenerateMipmap(GL_TEXTURE_2D);
        }
        glPixelStorei(GL_UNPACK_ALIGNMENT, previousAlignment);
        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previousTexture));

        const GLenum uploadError = glGetError();

        if (uploadError != GL_NO_ERROR) {
            release();

            Log::error("GPU texture upload failed: ", uploadError);

            return;
        }

        m_Filterable = magFilter == GL_LINEAR &&
            (minFilter == GL_LINEAR_MIPMAP_LINEAR || minFilter == GL_LINEAR_MIPMAP_NEAREST);
        m_Width = width;
        m_Height = height;
        m_Encoding = encoding;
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
        m_Filterable = std::exchange(other.m_Filterable, false);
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