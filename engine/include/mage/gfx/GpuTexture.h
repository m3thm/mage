#pragma once

#include <mage/core/TextureData.h>

namespace mage {

    class GpuTexture {
    public:
        GpuTexture() = default;

        explicit GpuTexture(const TextureData& data);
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
        unsigned int m_Texture = 0;

        int m_Width = 0;
        int m_Height = 0;

        TextureEncoding m_Encoding = TextureEncoding::Linear;

        void release() noexcept;
        void takeOwnership(GpuTexture& other) noexcept;
    };

}