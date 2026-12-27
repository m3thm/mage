#pragma once

#include <mage/core/MeshData.h>

namespace mage::MeshBuilder {

    MeshData makeCube(float edgeLength = 1.0f);

    // Square quad in the XY plane, centred at the origin, with its front facing +Z.
    MeshData makeQuad(float edgeLength = 1.0f);

    // Unit sphere centred at the origin, Y up.
    MeshData makeSphere();
}