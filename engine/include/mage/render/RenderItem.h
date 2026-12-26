#pragma once

#include <mage/core/Handle.h>
#include <glm/glm.hpp>
#include <cstdint>

namespace mage {
    namespace RenderFlags {
        inline constexpr std::uint32_t CastsShadow = 1u << 0;
    }

    struct RenderItem {
        MeshHandle mesh{};
        MaterialHandle material{};

        glm::mat4 world{ 1.0f };

        std::uint32_t flags = 0;
    };

}