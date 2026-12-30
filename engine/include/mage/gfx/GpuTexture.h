#pragma once

#include <mage/core/TextureData.h>

namespace mage {
    namespace gfx { class EnvironmentBaker; }
    struct ModelImage;
    struct ModelSampler;

    class GpuTexture {
    public:
        GpuTexture() = default;

        explicit GpuTexture(const TextureData& data);
        GpuTexture(const ModelImage& image, TextureEncoding encoding, const ModelSampler& sampler, int maskThreshold = 0);
        ~GpuTexture();

        GpuTexture(const GpuTexture&) = delete;
        GpuTexture& operator=(const GpuTexture&) = delete;

        GpuTexture(GpuTexture&& other) noexcept;
        GpuTexture& operator=(GpuTexture&& other) noexcept;

        bool isValid() const;

        int getWidth() const;
        int getHeight() const;

        TextureEncoding getEncoding() const;

        void bindToUnit(unsigned int unit) const;

    private:
        friend class gfx::EnvironmentBaker;
        friend class ResourceManager;
        static float anisotropyLimit();
        void setAnisotropy(float level);
        bool m_Filterable = false;
        unsigned int m_Texture = 0;

        int m_Width = 0;
        int m_Height = 0;

        TextureEncoding m_Encoding = TextureEncoding::Linear;

        void upload(int width, int height, const std::vector<std::uint8_t>& pixels,
            TextureEncoding encoding, const ModelSampler& sampler, const std::vector<ModelImage>& levels);
        void release() noexcept;
        void takeOwnership(GpuTexture& other) noexcept;
    };

}