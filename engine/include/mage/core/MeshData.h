#pragma once

#include <mage/core/Vertex.h>
#include <mage/core/AABB.h>

#include <vector>
#include <cstdint>

namespace mage {

    struct Submesh {
        std::uint32_t firstIndex = 0;
        std::uint32_t indexCount = 0;
        std::uint32_t materialSlot = 0;
    };

    struct MeshData {
        std::vector<Vertex> vertices;
        std::vector<std::uint32_t> indices;
        std::vector<Submesh> submeshes;

        AABB bounds;

        void recalculateBounds();
    };

}