#pragma once

namespace mage::gfx {

    struct FramebufferDesc {
        int width = 0;
        int height = 0;
    };

    class Framebuffer {
    public:
        Framebuffer() = default;
        ~Framebuffer();

        Framebuffer(const Framebuffer&) = delete;
        Framebuffer& operator=(const Framebuffer&) = delete;

        Framebuffer(Framebuffer&& other) noexcept;
        Framebuffer& operator=(Framebuffer&& other) noexcept;

        bool create(const FramebufferDesc& desc);
        void release() noexcept;

        bool isValid() const noexcept;
        int getWidth() const noexcept;
        int getHeight() const noexcept;

        void bind() const;
        void blitColorToDefault(int targetWidth, int targetHeight) const;

        static void bindDefault();

    private:
        unsigned int m_Framebuffer = 0;
        unsigned int m_ColorTexture = 0;
        unsigned int m_DepthRenderbuffer = 0;

        int m_Width = 0;
        int m_Height = 0;

        void takeOwnership(Framebuffer& other) noexcept;
    };

}