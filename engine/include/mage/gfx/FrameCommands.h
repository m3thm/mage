#pragma once

#include <mage/gfx/GlState.h>

namespace mage::gfx {

    void setViewport(int width, int height);

    void clearFrame(GlState& state, int width, int height, float red, float green, float blue, float alpha);

    void clearDepth(GlState& state, int width, int height, float depth);
}