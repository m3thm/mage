#pragma once

#include <mage/core/TextureData.h>
#include <mage/core/HdrImageData.h>

#include <filesystem>

namespace mage::ImageLoader {
    HdrImageData loadHDR(const std::filesystem::path& path);

    enum class RowOrder {
        TopFirst,
        BottomFirst
    };

    // The caller retains the encoded bytes. Reject oversized output before decoding.
    TextureData decodeRGBA8(const std::uint8_t* bytes, std::size_t size,
        TextureEncoding encoding, RowOrder rowOrder, std::size_t maxDecodedBytes);

    TextureData loadRGBA8(const std::filesystem::path& path, TextureEncoding encoding, RowOrder rowOrder);

}