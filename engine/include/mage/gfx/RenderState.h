#pragma once

#include <cstdint>

namespace mage {

    enum class CullMode : std::uint8_t {
        None,
        Front,
        Back
    };

    enum class BlendMode : std::uint8_t {
        Opaque,
        AlphaTest,
        AlphaBlend
    };

    struct RenderState {
        bool depthTest = true;
        bool depthWrite = true;

        CullMode cull = CullMode::Back;
        BlendMode blend = BlendMode::Opaque;
    };

}