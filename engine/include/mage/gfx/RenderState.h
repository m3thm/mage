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

    enum class DepthFunction : std::uint8_t {
        Less,
        LessEqual
    };

    struct RenderState {
        bool depthTest = true;
        bool depthWrite = true;
        DepthFunction depthFunction = DepthFunction::Less;

        CullMode cull = CullMode::Back;
        BlendMode blend = BlendMode::Opaque;

        bool polygonOffset = false;
        float polygonOffsetFactor = 0.0f;
        float polygonOffsetUnits = 0.0f;
    };
}