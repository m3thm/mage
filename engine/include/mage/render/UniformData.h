#pragma once

#include <array>
#include <cstddef>
#include <type_traits>
#include <cstdint>

namespace mage {

    using Float4 = std::array<float, 4>;
    using Matrix4Data = std::array<float, 16>;

    using Int4 = std::array<std::int32_t, 4>;

    inline constexpr std::size_t MaxLights = 8;
    inline constexpr unsigned int FrameBinding = 0;
    inline constexpr unsigned int LightBinding = 1;
    inline constexpr unsigned int MaterialBinding = 2;

    struct alignas(16) FrameData {
        Matrix4Data view;
        Matrix4Data projection;
        Matrix4Data viewProjection;

        Float4 eyeAndTime;
        Float4 clipAndExposure; // near, far, exposure, specular IBL strength
        Float4 fogColorDensity;
        Float4 fogParams; // start, base height, height falloff, reserved
    };

    struct alignas(16) MaterialData {
        Float4 baseColor;
        Float4 emissive;
        Float4 surface;
    };

    struct alignas(16) LightRecord {
        Float4 position;
        Float4 rayDirection;
        Float4 radiance;
        Int4 typeAndReserved;

        Float4 falloff;
    };

    struct alignas(16) LightData {
        Int4 countAndReserved;
        Float4 ambient;

        std::array<LightRecord, MaxLights> lights;

        Matrix4Data shadowViewProjection;
        Float4 shadowParameters;
    };

    static_assert(sizeof(float) == 4);

    static_assert(sizeof(FrameData) == 256);
    static_assert(alignof(FrameData) == 16);

    static_assert(offsetof(FrameData, projection) == 64);
    static_assert(offsetof(FrameData, viewProjection) == 128);
    static_assert(offsetof(FrameData, eyeAndTime) == 192);
    static_assert(offsetof(FrameData, clipAndExposure) == 208);

    static_assert(offsetof(FrameData, fogColorDensity) == 224);
    static_assert(offsetof(FrameData, fogParams) == 240);

    static_assert(sizeof(MaterialData) == 48);
    static_assert(alignof(MaterialData) == 16);

    static_assert(offsetof(MaterialData, emissive) == 16);
    static_assert(offsetof(MaterialData, surface) == 32);

    static_assert(std::is_standard_layout_v<FrameData>);
    static_assert(std::is_standard_layout_v<MaterialData>);
    static_assert(std::is_trivially_copyable_v<FrameData>);
    static_assert(std::is_trivially_copyable_v<MaterialData>);

    static_assert(sizeof(LightRecord) == 80);
    static_assert(alignof(LightRecord) == 16);

    static_assert(offsetof(LightRecord, rayDirection) == 16);
    static_assert(offsetof(LightRecord, radiance) == 32);
    static_assert(offsetof(LightRecord, typeAndReserved) == 48);
    static_assert(offsetof(LightRecord, falloff) == 64);

    static_assert(sizeof(LightData) == 752);
    static_assert(alignof(LightData) == 16);

    static_assert(offsetof(LightData, ambient) == 16);
    static_assert(offsetof(LightData, lights) == 32);
    static_assert(offsetof(LightData, shadowViewProjection) == 672);
    static_assert(offsetof(LightData, shadowParameters) == 736);

    static_assert(std::is_standard_layout_v<LightRecord>);
    static_assert(std::is_trivially_copyable_v<LightRecord>);

    static_assert(std::is_standard_layout_v<LightData>);
    static_assert(std::is_trivially_copyable_v<LightData>);
}