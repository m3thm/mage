#pragma once

#include <mage/core/Handle.h>
#include <glm/glm.hpp>
#include <cstdint>

namespace mage {

    struct RenderItem {
        MeshHandle mesh{};
        MaterialHandle material{};

        glm::mat4 world{ 1.0f };

        std::uint32_t flags = 0;
    };

}