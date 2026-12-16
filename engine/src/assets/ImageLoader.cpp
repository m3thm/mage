#include <mage/assets/ImageLoader.h>

#include <stb_image.h>

#include <fstream>
#include <limits>
#include <memory>
#include <algorithm>
#include <stdexcept>

namespace mage::ImageLoader {
    static std::vector<std::uint8_t> readEncodedImage(const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary | std::ios::ate);

        if (!input) {
            throw std::runtime_error("Cannot open image: " + path.u8string());
        }

        const std::streamoff length = input.tellg();

        if (length <= 0 ||
            length > std::numeric_limits<int>::max() ||
            length > std::numeric_limits<std::streamsize>::max()) {
            throw std::runtime_error("Unsupported image file size");
        }

        std::vector<std::uint8_t> bytes(static_cast<std::size_t>(length));

        input.seekg(0);

        if (!input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(length))) {
            throw std::runtime_error("Cannot read image: " + path.u8string());
        }

        return bytes;
    }

    TextureData loadRGBA8(const std::filesystem::path& path, TextureEncoding encoding, RowOrder rowOrder) {
        const auto encoded = readEncodedImage(path);

        TextureData result;
        result.encoding = encoding;

        using DecodedImage = std::unique_ptr<stbi_uc, decltype(&stbi_image_free)>;

        DecodedImage decoded(
            stbi_load_from_memory(
                encoded.data(),
                static_cast<int>(encoded.size()),
                &result.width,
                &result.height,
                nullptr,
                STBI_rgb_alpha
            ),
            &stbi_image_free
        );

        if (!decoded) {
            throw std::runtime_error("Image decoding failed: " + path.u8string());
        }

        const auto byteCount = TextureData::byteCountFor(result.width,result.height);

        if (byteCount == 0) {
            throw std::runtime_error("Invalid decoded image dimensions");
        }

        result.pixels.assign(decoded.get(), decoded.get() + byteCount);

        if (rowOrder == RowOrder::BottomFirst) {
            const auto rowBytes = static_cast<std::size_t>(result.width) * 4;
            const auto rows = static_cast<std::size_t>(result.height);

            auto* storage = result.pixels.data();

            for (std::size_t row = 0; row < rows / 2; ++row) {
                auto* first = storage + row * rowBytes;
                auto* opposite = storage + (rows - 1 - row) * rowBytes;
                std::swap_ranges(first, first + rowBytes, opposite);
            }
        }

        if (!result.isValid()) {
            throw std::runtime_error("Invalid texture data");
        }

        return result;
    }
}