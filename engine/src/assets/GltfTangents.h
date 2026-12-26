#pragma once

#include <mage/core/MeshData.h>

namespace mage::GltfLoader::detail {
    // Requires validated triangle indices. Preserve triangle and submesh order.
    void generateFlatNormals(MeshData& mesh);
    bool generateTangents(MeshData& mesh);
}
