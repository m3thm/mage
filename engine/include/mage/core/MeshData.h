#pragma once

#include <mage/core/Vertex.h>
#include <mage/core/AABB.h>

#include <vector>
#include <cstdint>

namespace mage {
    inline constexpr std::size_t MaxJoints = 128;
    struct VertexSkin {
        std::uint16_t joints[4]{};
        float weights[4]{};
    };
    static_assert(sizeof(VertexSkin) == 24 && sizeof(Vertex) == 48);

    struct Submesh {
        std::uint32_t firstIndex = 0;
        std::uint32_t indexCount = 0;
        std::uint32_t materialSlot = 0;
    };

    struct MeshData {
        std::vector<Vertex> vertices;
        std::vector<std::uint32_t> indices;
        std::vector<Submesh> submeshes;
        std::vector<VertexSkin> skin;

        AABB bounds;

        void recalculateBounds();
    };

}