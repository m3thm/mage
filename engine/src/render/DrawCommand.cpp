#include <mage/render/DrawCommand.h>

#include <cassert>
#include <cmath>
#include <cstring>
#include <limits>

namespace mage {

    std::optional<std::uint64_t> makeOpaqueSortKey(ShaderHandle shader, MaterialHandle material, MeshHandle mesh, float viewDepth) noexcept {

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

        return (std::uint64_t{ shader.index } << 50) |
            (std::uint64_t{ material.index } << 34) |
            (std::uint64_t{ mesh.index } << 18) |
            std::uint64_t{ depthKey };
    }

}