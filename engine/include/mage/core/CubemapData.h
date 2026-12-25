#pragma once

#include <mage/core/TextureData.h>

#include <array>
#include <cstddef>

namespace mage {

    enum class CubemapFace : std::size_t {
        PositiveX = 0,
        NegativeX,
        PositiveY,
        NegativeY,
        PositiveZ,
        NegativeZ,

        Count
    };

    constexpr std::size_t cubemapFaceIndex(CubemapFace face) noexcept {
        return static_cast<std::size_t>(face);
    }

    using CubemapFaces = std::array<TextureData, cubemapFaceIndex(CubemapFace::Count)>;

    struct CubemapData {
        CubemapFaces faces{};

        TextureData& face(CubemapFace which) noexcept {
            return faces[cubemapFaceIndex(which)];
        }

        const TextureData& face(CubemapFace which) const noexcept {
            return faces[cubemapFaceIndex(which)];
        }

        bool isValid() const;
        int faceSize() const;
        TextureEncoding encoding() const;
    };

}