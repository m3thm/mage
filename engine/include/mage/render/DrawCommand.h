#pragma once

#include <mage/core/Handle.h>
#include <cstdint>
#include <optional>

namespace mage {

    struct DrawCommand {
        std::uint64_t sortKey = 0;
        std::uint32_t itemIndex = 0;
    };

    std::optional<std::uint64_t> makeOpaqueSortKey(ShaderHandle shader, MaterialHandle material, MeshHandle mesh, float viewDepth, bool alphaTested = false) noexcept;
    
    // Builds an ascending key that draws farther transparent items first.
    std::optional<std::uint64_t> makeTransparentSortKey(MaterialHandle material, MeshHandle mesh, float viewDepth) noexcept;

    // Depth-only first, then masked material, then mesh. No depth ordering.
    std::optional<std::uint64_t> makeShadowSortKey(MeshHandle mesh, bool alphaTested = false, MaterialHandle material = {}) noexcept;
}