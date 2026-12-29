#include <mage/gfx/Framebuffer.h>
#include <mage/core/Log.h>

#include <glad/glad.h>

#include <utility>

namespace mage::gfx {

    namespace {

        bool hasPendingError() {
            return glGetError() != GL_NO_ERROR;
        }

    }

    Framebuffer::~Framebuffer() {
        release();
    }

    int Framebuffer::getMaxSampleCount() {
        GLint maxSamples = 0;

        glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);

        return maxSamples > 0 ? static_cast<int>(maxSamples) : 0;
    }

    bool Framebuffer::create(const FramebufferDesc& desc) {
        if (desc.color != FramebufferColor::RGBA16F &&
            desc.color != FramebufferColor::RGBA8) return false;

        const bool bytes = desc.color == FramebufferColor::RGBA8;
        const GLenum format = bytes ? GL_RGBA8 : GL_RGBA16F;

        if (isValid()) {
            Log::error("Framebuffer already owns resources");
            return false;
        }

        if (desc.width <= 0 || desc.height <= 0) {
            Log::error("Invalid framebuffer dimensions");
            return false;
        }

        if (desc.samples < 1) {
            Log::error("Invalid framebuffer sample count");
            return false;
        }

        if (desc.layout == FramebufferLayout::DepthOnly && desc.samples != 1) {
            Log::error("Depth-only framebuffer must be single-sampled");
            return false;
        }

        if (hasPendingError()) {
            Log::error("OpenGL error pending before framebuffer creation");
            return false;
        }

        GLint maxTextureSize = 0;
        GLint maxRenderbufferSize = 0;
        GLint maxSamples = 0;

        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTextureSize);
        glGetIntegerv(GL_MAX_RENDERBUFFER_SIZE, &maxRenderbufferSize);
        glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);

        if (maxTextureSize <= 0 || maxRenderbufferSize <= 0 ||
            desc.width > maxTextureSize || desc.height > maxTextureSize ||
            desc.width > maxRenderbufferSize || desc.height > maxRenderbufferSize) {
            Log::error("Framebuffer dimensions exceed supported limits");
            return false;
        }

        if (desc.samples > maxSamples) {
            Log::error("Framebuffer sample count exceeds supported limit: ", desc.samples, " > ", maxSamples);
            return false;
        }

        GLint previousDrawFramebuffer = 0;
        GLint previousReadFramebuffer = 0;
        GLint previousTexture = 0;
        GLint previousRenderbuffer = 0;

        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &previousDrawFramebuffer);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &previousReadFramebuffer);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
        glGetIntegerv(GL_RENDERBUFFER_BINDING, &previousRenderbuffer);

        const auto restoreBindings = [&]() {
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(previousDrawFramebuffer));
            glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(previousReadFramebuffer));
            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previousTexture));
            glBindRenderbuffer(GL_RENDERBUFFER, static_cast<GLuint>(previousRenderbuffer));
            };

        const bool depthOnly = desc.layout == FramebufferLayout::DepthOnly;
        const bool multisampled = !depthOnly && desc.samples > 1;

        glGenFramebuffers(1, &m_Framebuffer);

        if (depthOnly) {
            glGenTextures(1, &m_DepthTexture);
        }
        else {
            glGenRenderbuffers(1, &m_DepthRenderbuffer);

            if (multisampled) {
                glGenRenderbuffers(1, &m_ColorRenderbuffer);
            }
            else {
                glGenTextures(1, &m_ColorTexture);
            }
        }

        const bool allocated = m_Framebuffer != 0 && (depthOnly
            ? m_DepthTexture != 0
            : m_DepthRenderbuffer != 0 && (multisampled ? m_ColorRenderbuffer != 0 : m_ColorTexture != 0));

        if (!allocated) {
            Log::error("Could not allocate framebuffer objects");
            release();
            restoreBindings();
            return false;
        }

        glBindFramebuffer(GL_FRAMEBUFFER, m_Framebuffer);

        if (depthOnly) {
            constexpr GLfloat borderColor[] = { 1.0f, 1.0f, 1.0f, 1.0f };

            glBindTexture(GL_TEXTURE_2D, m_DepthTexture);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, desc.width, desc.height, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);

            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
            glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);

            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, m_DepthTexture, 0);

            glDrawBuffer(GL_NONE);
            glReadBuffer(GL_NONE);
        }
        else {
            if (multisampled) {
                glBindRenderbuffer(GL_RENDERBUFFER, m_ColorRenderbuffer);
                glRenderbufferStorageMultisample(GL_RENDERBUFFER, desc.samples, format, desc.width, desc.height);
                glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, m_ColorRenderbuffer);
            }
            else {
                glBindTexture(GL_TEXTURE_2D, m_ColorTexture);
                glTexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(format), desc.width, desc.height, 0, GL_RGBA, bytes ? GL_UNSIGNED_BYTE : GL_FLOAT, nullptr);

                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_ColorTexture, 0);
            }

            glBindRenderbuffer(GL_RENDERBUFFER, m_DepthRenderbuffer);

            if (multisampled) {
                glRenderbufferStorageMultisample(GL_RENDERBUFFER, desc.samples, GL_DEPTH_COMPONENT24, desc.width, desc.height);
            }
            else {
                glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, desc.width, desc.height);
            }

            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_DepthRenderbuffer);
        }

        const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
        const GLenum error = glGetError();

        const bool complete = status == GL_FRAMEBUFFER_COMPLETE && error == GL_NO_ERROR;

        if (!complete) {
            Log::error("Framebuffer creation failed: status ", status, ", GL error ", error);
            release();
        }
        else {
            m_Width = desc.width;
            m_Height = desc.height;
            m_Samples = desc.samples;
        }

        restoreBindings();

        return complete;
    }

    void Framebuffer::release() noexcept {
        if (m_DepthTexture != 0) {
            glDeleteTextures(1, &m_DepthTexture);
        }

        if (m_DepthRenderbuffer != 0) {
            glDeleteRenderbuffers(1, &m_DepthRenderbuffer);
        }

        if (m_ColorRenderbuffer != 0) {
            glDeleteRenderbuffers(1, &m_ColorRenderbuffer);
        }

        if (m_ColorTexture != 0) {
            glDeleteTextures(1, &m_ColorTexture);
        }

        if (m_Framebuffer != 0) {
            glDeleteFramebuffers(1, &m_Framebuffer);
        }

        m_Framebuffer = 0;
        m_ColorTexture = 0;
        m_ColorRenderbuffer = 0;
        m_DepthRenderbuffer = 0;
        m_DepthTexture = 0;
        m_Width = 0;
        m_Height = 0;
        m_Samples = 0;
    }

    void Framebuffer::takeOwnership(Framebuffer& other) noexcept {
        m_Framebuffer = std::exchange(other.m_Framebuffer, 0u);
        m_ColorTexture = std::exchange(other.m_ColorTexture, 0u);
        m_ColorRenderbuffer = std::exchange(other.m_ColorRenderbuffer, 0u);
        m_DepthRenderbuffer = std::exchange(other.m_DepthRenderbuffer, 0u);
        m_DepthTexture = std::exchange(other.m_DepthTexture, 0u);

        m_Width = std::exchange(other.m_Width, 0);
        m_Height = std::exchange(other.m_Height, 0);
        m_Samples = std::exchange(other.m_Samples, 0);
    }

    Framebuffer::Framebuffer(Framebuffer&& other) noexcept {
        takeOwnership(other);
    }

    Framebuffer& Framebuffer::operator=(Framebuffer&& other) noexcept {
        if (this != &other) {
            release();
            takeOwnership(other);
        }

        return *this;
    }

    bool Framebuffer::isValid() const noexcept {
        if (m_Framebuffer == 0 || m_Samples < 1) {
            return false;
        }

        if (m_DepthTexture != 0) {
            return m_Samples == 1 &&
                m_DepthRenderbuffer == 0 &&
                m_ColorTexture == 0 &&
                m_ColorRenderbuffer == 0;
        }

        if (m_DepthRenderbuffer == 0) {
            return false;
        }

        return m_Samples > 1 ? m_ColorRenderbuffer != 0 : m_ColorTexture != 0;
    }

    bool Framebuffer::isDepthOnly() const noexcept {
        return isValid() && m_DepthTexture != 0;
    }

    int Framebuffer::getWidth() const noexcept {
        return m_Width;
    }

    int Framebuffer::getHeight() const noexcept {
        return m_Height;
    }

    int Framebuffer::getSampleCount() const noexcept {
        return m_Samples;
    }

    bool Framebuffer::isMultisampled() const noexcept {
        return isValid() && m_Samples > 1;
    }

    void Framebuffer::bind() const {
        if (!isValid()) {
            Log::error("Cannot bind invalid framebuffer");
            return;
        }

        glBindFramebuffer(GL_FRAMEBUFFER, m_Framebuffer);
    }

    void Framebuffer::bindDefault() {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void Framebuffer::bindColorTexture(unsigned int unit) const {
        constexpr unsigned int supportedUnits = 16;

        if (m_ColorTexture == 0 || unit >= supportedUnits) {
            Log::error("Invalid framebuffer colour texture binding request");
            return;
        }

        glActiveTexture(GL_TEXTURE0 + unit);
        glBindTexture(GL_TEXTURE_2D, m_ColorTexture);
    }

    void Framebuffer::bindDepthTexture(unsigned int unit) const {
        constexpr unsigned int supportedUnits = 16;

        if (m_DepthTexture == 0 || unit >= supportedUnits) {
            Log::error("Invalid framebuffer depth texture binding request");
            return;
        }

        glActiveTexture(GL_TEXTURE0 + unit);
        glBindTexture(GL_TEXTURE_2D, m_DepthTexture);
    }

    bool Framebuffer::resolveColorTo(Framebuffer& destination) const {
        if (!isMultisampled()) {
            Log::error("Resolve source must be a valid multisampled framebuffer");
            return false;
        }

        if (!destination.isValid() || destination.isMultisampled() || destination.isDepthOnly()) {
            Log::error("Resolve destination must be a valid single-sample colour framebuffer");
            return false;
        }

        if (m_Width != destination.m_Width || m_Height != destination.m_Height) {
            Log::error("Resolve framebuffer dimensions do not match");
            return false;
        }

        GLint previousReadFramebuffer = 0;
        GLint previousDrawFramebuffer = 0;

        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &previousReadFramebuffer);
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &previousDrawFramebuffer);

        const GLuint sourceFramebuffer = static_cast<GLuint>(m_Framebuffer);
        const GLuint destinationFramebuffer = static_cast<GLuint>(destination.m_Framebuffer);
        const GLuint previousRead = static_cast<GLuint>(previousReadFramebuffer);
        const GLuint previousDraw = static_cast<GLuint>(previousDrawFramebuffer);

        if (previousRead != sourceFramebuffer) {
            glBindFramebuffer(GL_READ_FRAMEBUFFER, sourceFramebuffer);
        }

        if (previousDraw != destinationFramebuffer) {
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, destinationFramebuffer);
        }

        glBlitFramebuffer(0, 0, m_Width, m_Height, 0, 0, destination.m_Width, destination.m_Height, GL_COLOR_BUFFER_BIT, GL_NEAREST);

        if (previousRead != sourceFramebuffer) {
            glBindFramebuffer(GL_READ_FRAMEBUFFER, previousRead);
        }

        if (previousDraw != destinationFramebuffer) {
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, previousDraw);
        }

        return true;
    }

}