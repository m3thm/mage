#pragma once

#include <cstdint>
#include <cstddef>
#include <vector>

namespace mage {

    enum class TextureEncoding {
        Linear,
        SRGB
    };

    struct TextureData {
        int width = 0;
        int height = 0;

        TextureEncoding encoding = TextureEncoding::Linear;

        std::vector<std::uint8_t> pixels;

        bool isValid() const;

        static std::size_t byteCountFor(int width, int height);
    };

}