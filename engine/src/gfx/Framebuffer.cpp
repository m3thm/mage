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

    bool Framebuffer::create(const FramebufferDesc& desc) {
        if (isValid()) {
            Log::error("Framebuffer already owns resources");
            return false;
        }

        if (desc.width <= 0 || desc.height <= 0) {
            Log::error("Invalid framebuffer dimensions");
            return false;
        }

        if (hasPendingError()) {
            Log::error("OpenGL error pending before framebuffer creation");
            return false;
        }

        GLint maxTextureSize = 0;
        GLint maxRenderbufferSize = 0;

        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTextureSize);
        glGetIntegerv(GL_MAX_RENDERBUFFER_SIZE, &maxRenderbufferSize);

        if (maxTextureSize <= 0 || maxRenderbufferSize <= 0 ||
            desc.width > maxTextureSize || desc.height > maxTextureSize ||
            desc.width > maxRenderbufferSize || desc.height > maxRenderbufferSize) {
            Log::error("Framebuffer dimensions exceed supported limits");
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

        glGenFramebuffers(1, &m_Framebuffer);
        glGenTextures(1, &m_ColorTexture);
        glGenRenderbuffers(1, &m_DepthRenderbuffer);

        if (m_Framebuffer == 0 || m_ColorTexture == 0 || m_DepthRenderbuffer == 0) {
            Log::error("Could not allocate framebuffer objects");
            release();
            restoreBindings();
            return false;
        }

        glBindFramebuffer(GL_FRAMEBUFFER, m_Framebuffer);

        glBindTexture(GL_TEXTURE_2D, m_ColorTexture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, desc.width, desc.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_ColorTexture, 0);

        glBindRenderbuffer(GL_RENDERBUFFER, m_DepthRenderbuffer);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, desc.width, desc.height);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_DepthRenderbuffer);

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
        }

        restoreBindings();

        return complete;
    }

    void Framebuffer::release() noexcept {
        if (m_DepthRenderbuffer != 0) {
            glDeleteRenderbuffers(1, &m_DepthRenderbuffer);
        }

        if (m_ColorTexture != 0) {
            glDeleteTextures(1, &m_ColorTexture);
        }

        if (m_Framebuffer != 0) {
            glDeleteFramebuffers(1, &m_Framebuffer);
        }

        m_Framebuffer = 0;
        m_ColorTexture = 0;
        m_DepthRenderbuffer = 0;
        m_Width = 0;
        m_Height = 0;
    }

    void Framebuffer::takeOwnership(Framebuffer& other) noexcept {
        m_Framebuffer = std::exchange(other.m_Framebuffer, 0u);
        m_ColorTexture = std::exchange(other.m_ColorTexture, 0u);
        m_DepthRenderbuffer = std::exchange(other.m_DepthRenderbuffer, 0u);
        m_Width = std::exchange(other.m_Width, 0);
        m_Height = std::exchange(other.m_Height, 0);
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
        return m_Framebuffer != 0 && m_ColorTexture != 0 && m_DepthRenderbuffer != 0;
    }

    int Framebuffer::getWidth() const noexcept {
        return m_Width;
    }

    int Framebuffer::getHeight() const noexcept {
        return m_Height;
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

    void Framebuffer::blitColorToDefault(int targetWidth, int targetHeight) const {
        if (!isValid() || targetWidth <= 0 || targetHeight <= 0) {
            Log::error("Invalid framebuffer blit request");
            return;
        }

        glBindFramebuffer(GL_READ_FRAMEBUFFER, m_Framebuffer);
        glReadBuffer(GL_COLOR_ATTACHMENT0);

        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        glDrawBuffer(GL_BACK);

        glBlitFramebuffer(0, 0, m_Width, m_Height, 0, 0, targetWidth, targetHeight, GL_COLOR_BUFFER_BIT, GL_NEAREST);

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

}