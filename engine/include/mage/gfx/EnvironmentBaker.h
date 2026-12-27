#pragma once

#include <mage/core/HdrImageData.h>
#include <mage/gfx/GpuCubemap.h>
#include <mage/gfx/GlState.h>
#include <mage/gfx/GpuTexture.h>

namespace mage::gfx {
    class EnvironmentBaker {
    public:
        static GpuCubemap capture(const HdrImageData& image, int size, GlState& state);
        static GpuCubemap irradiance(const GpuCubemap& source, GlState& state);

        static GpuCubemap prefilter(const GpuCubemap& source, GlState& state);
        static GpuTexture integrateBrdf(GlState& state);
    private:
        enum class Output { Environment, Irradiance, Prefilter };
        static GpuCubemap bake(const HdrImageData* panorama,
            const GpuCubemap* source, int size, GlState& state, Output output);
    };
}