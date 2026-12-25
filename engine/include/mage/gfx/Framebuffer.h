#pragma once

namespace mage::gfx {

    struct FramebufferDesc {
        int width = 0;
        int height = 0;
        int samples = 1;
    };

    class Framebuffer {
    public:
        Framebuffer() = default;
        ~Framebuffer();

        Framebuffer(const Framebuffer&) = delete;
        Framebuffer& operator=(const Framebuffer&) = delete;

        Framebuffer(Framebuffer&& other) noexcept;
        Framebuffer& operator=(Framebuffer&& other) noexcept;

        static int getMaxSampleCount();

        bool create(const FramebufferDesc& desc);
        void release() noexcept;

        bool isValid() const noexcept;
        int getWidth() const noexcept;
        int getHeight() const noexcept;
        int getSampleCount() const noexcept;
        bool isMultisampled() const noexcept;

        void bind() const;
        void bindColorTexture(unsigned int unit) const;

        // Resolves the colour attachment of a multisampled framebuffer into a
        // same-sized single-sample destination.
        bool resolveColorTo(Framebuffer& destination) const;

        static void bindDefault();

    private:
        unsigned int m_Framebuffer = 0;
        unsigned int m_ColorTexture = 0;
        unsigned int m_ColorRenderbuffer = 0;
        unsigned int m_DepthRenderbuffer = 0;

        int m_Width = 0;
        int m_Height = 0;
        int m_Samples = 0;

        void takeOwnership(Framebuffer& other) noexcept;
    };

}