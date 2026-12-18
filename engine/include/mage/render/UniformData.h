#pragma once

#include <array>
#include <cstddef>
#include <type_traits>

namespace mage {

    using Float4 = std::array<float, 4>;
    using Matrix4Data = std::array<float, 16>;

    inline constexpr unsigned int FrameBinding = 0;
    inline constexpr unsigned int LightBinding = 1;
    inline constexpr unsigned int MaterialBinding = 2;

    struct alignas(16) FrameData {
        Matrix4Data view;
        Matrix4Data projection;
        Matrix4Data viewProjection;

        Float4 eyeAndTime;
        Float4 clipAndExposure;
    };

    struct alignas(16) MaterialData {
        Float4 baseColor;
        Float4 emissive;
        Float4 surface;
    };

    static_assert(sizeof(float) == 4);

    static_assert(sizeof(FrameData) == 224);
    static_assert(alignof(FrameData) == 16);

    static_assert(offsetof(FrameData, projection) == 64);
    static_assert(offsetof(FrameData, viewProjection) == 128);
    static_assert(offsetof(FrameData, eyeAndTime) == 192);
    static_assert(offsetof(FrameData, clipAndExposure) == 208);

    static_assert(sizeof(MaterialData) == 48);
    static_assert(alignof(MaterialData) == 16);

    static_assert(offsetof(MaterialData, emissive) == 16);
    static_assert(offsetof(MaterialData, surface) == 32);

    static_assert(std::is_standard_layout_v<FrameData>);
    static_assert(std::is_standard_layout_v<MaterialData>);
    static_assert(std::is_trivially_copyable_v<FrameData>);
    static_assert(std::is_trivially_copyable_v<MaterialData>);

}