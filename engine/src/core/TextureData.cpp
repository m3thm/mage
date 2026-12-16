#include <mage/core/TextureData.h>

#include <limits>

namespace mage {

    std::size_t TextureData::byteCountFor(int width, int height) {
        if (width <= 0 || height <= 0) {
            return 0;
        }

        const auto w = static_cast<std::size_t>(width);
        const auto h = static_cast<std::size_t>(height);

        constexpr auto maximum = std::numeric_limits<std::size_t>::max();

        if (w > maximum / 4 / h) {
            return 0;
        }

        return w * h * 4;
    }

    bool TextureData::isValid() const {
        const auto expected = byteCountFor(width, height);
        const bool supportedEncoding = encoding == TextureEncoding::Linear || encoding == TextureEncoding::SRGB;
        return supportedEncoding && expected != 0 && pixels.size() == expected;
    }

}