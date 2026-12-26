#include <mage/render/DrawCommand.h>

#include <cassert>
#include <cmath>
#include <cstring>
#include <limits>

namespace mage {

    std::optional<std::uint64_t> makeOpaqueSortKey(ShaderHandle shader, MaterialHandle material, MeshHandle mesh, float viewDepth, bool alphaTested) noexcept {

        constexpr std::uint32_t maxShaderIndex = (1u << 10) - 1u;
        constexpr std::uint32_t maxResourceIndex = (1u << 16) - 1u;

        const bool fits = shader.index <= maxShaderIndex && material.index <= maxResourceIndex && mesh.index <= maxResourceIndex;

        assert(fits && "Opaque sort key field overflow");

        if (!fits || !shader.valid() || !material.valid() || !mesh.valid() || !std::isfinite(viewDepth)) {
            return std::nullopt;
        }

        static_assert(sizeof(float) == sizeof(std::uint32_t));
        static_assert(std::numeric_limits<float>::is_iec559);

        const float depth = viewDepth > 0.0f ? viewDepth : 0.0f;

        std::uint32_t depthBits = 0;

        std::memcpy(&depthBits, &depth, sizeof(depthBits));

        const std::uint32_t depthKey = depthBits >> 14;

        return (std::uint64_t{ alphaTested } << 60) |
            (std::uint64_t{ shader.index } << 50) |
            (std::uint64_t{ material.index } << 34) |
            (std::uint64_t{ mesh.index } << 18) |
            std::uint64_t{ depthKey };
    }

    std::optional<std::uint64_t> makeTransparentSortKey(MaterialHandle material, MeshHandle mesh, float viewDepth) noexcept {
        constexpr std::uint32_t maxResourceIndex = (1u << 16) - 1u;
        constexpr std::uint32_t depthMask = (1u << 28) - 1u;

        const bool fits = material.index <= maxResourceIndex && mesh.index <= maxResourceIndex;

        assert(fits && "Transparent sort key field overflow");

        if (!fits || !material.valid() || !mesh.valid() || !std::isfinite(viewDepth)) {
            return std::nullopt;
        }

        static_assert(sizeof(float) == sizeof(std::uint32_t));
        static_assert(std::numeric_limits<float>::is_iec559);

        const float depth = viewDepth > 0.0f ? viewDepth : 0.0f;

        std::uint32_t depthBits = 0;

        std::memcpy(&depthBits, &depth, sizeof(depthBits));

        const std::uint32_t distanceKey = depthBits >> 4;
        const std::uint32_t invertedDepth = (~distanceKey) & depthMask;

        // Layer 0 occupies bits 63-60 and stays zero for transparent commands.
        return (std::uint64_t{ invertedDepth } << 32) | (std::uint64_t{ material.index } << 16) | std::uint64_t{ mesh.index };
    }

    std::optional<std::uint64_t> makeShadowSortKey(MeshHandle mesh, bool alphaTested, MaterialHandle material) noexcept {
        constexpr std::uint32_t maxResourceIndex = (1u << 16) - 1u;

        const bool fits = mesh.index <= maxResourceIndex;

        assert(fits && "Shadow sort key field overflow");

        if (!fits || !mesh.valid() || (alphaTested && (!material.valid() || material.index > maxResourceIndex))) {
            return std::nullopt;
        }

        // Bits 63-60 select the depth-only program (0) or its alpha-test
        // variant (1). Material in bits 47-32 groups mask bindings before mesh.
        const std::uint32_t programLayer = alphaTested ? 1u : 0u;

        return (std::uint64_t{ programLayer } << 60) |
            (std::uint64_t{ alphaTested ? material.index : 0u } << 32) | mesh.index;
    }
}