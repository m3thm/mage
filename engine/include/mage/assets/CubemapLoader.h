#pragma once

#include <mage/assets/ImageLoader.h>
#include <mage/core/CubemapData.h>

#include <array>
#include <filesystem>

namespace mage::CubemapLoader {

    using FacePaths = std::array<std::filesystem::path, cubemapFaceIndex(CubemapFace::Count)>;

    CubemapData loadRGBA8(const FacePaths& facePaths, TextureEncoding encoding, ImageLoader::RowOrder rowOrder);

}