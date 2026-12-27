#pragma once

#include <mage/core/CubemapData.h>

namespace mage {
    namespace gfx { class EnvironmentBaker; }

    class GpuCubemap {
    public:
        GpuCubemap() = default;

        explicit GpuCubemap(const CubemapData& data);
        ~GpuCubemap();

        GpuCubemap(const GpuCubemap&) = delete;
        GpuCubemap& operator=(const GpuCubemap&) = delete;

        GpuCubemap(GpuCubemap&& other) noexcept;
        GpuCubemap& operator=(GpuCubemap&& other) noexcept;

        bool isValid() const;
        int getFaceSize() const;
        TextureEncoding getEncoding() const;

        void bindToUnit(unsigned int unit) const;

    private:
        friend class gfx::EnvironmentBaker;

        unsigned int m_Texture = 0;
        int m_FaceSize = 0;
        TextureEncoding m_Encoding = TextureEncoding::Linear;

        void release() noexcept;
        void takeOwnership(GpuCubemap& other) noexcept;
    };

}