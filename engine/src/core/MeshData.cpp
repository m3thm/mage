#include <mage/core/MeshData.h>

namespace mage {

    void MeshData::recalculateBounds() {
        AABB result;

        for (const Vertex& vertex : vertices) {
            result.expand(vertex.position);
        }

        bounds = result;
    }

}