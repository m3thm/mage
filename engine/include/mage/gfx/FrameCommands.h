#pragma once

namespace mage::gfx {

    void enableDepthTesting();

    void setWireframe(bool enabled);

    void clearFrame(
        int width,
        int height,
        float red,
        float green,
        float blue,
        float alpha
    );

}