#pragma once

#include <mage/gfx/RenderState.h>

namespace mage::gfx {

    void enableDepthTesting();

    void setWireframe(bool enabled);

    void clearFrame(int width, int height, float red, float green, float blue, float alpha);

    void applyRenderState(const RenderState& state);

}