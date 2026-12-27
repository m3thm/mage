#pragma once

#include <mage/core/HdrImageData.h>
#include <mage/gfx/GpuCubemap.h>
#include <mage/gfx/GlState.h>

namespace mage::gfx {
    class EnvironmentBaker {
    public:
        static GpuCubemap capture(const HdrImageData& image, int size, GlState& state);
    };
}