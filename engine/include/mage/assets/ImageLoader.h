#pragma once

#include <mage/core/TextureData.h>

#include <filesystem>

namespace mage::ImageLoader {

    enum class RowOrder {
        TopFirst,
        BottomFirst
    };

    TextureData loadRGBA8(const std::filesystem::path& path, TextureEncoding encoding, RowOrder rowOrder);

}