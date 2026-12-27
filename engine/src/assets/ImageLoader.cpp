#include <mage/assets/ImageLoader.h>

#include <stb_image.h>

#include <fstream>
#include <limits>
#include <memory>
#include <algorithm>
#include <stdexcept>
#include <cmath>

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

    HdrImageData loadHDR(const std::filesystem::path& path) {
        const auto bytes = readEncodedImage(path);
        const int length = static_cast<int>(bytes.size());
        int w = 0, h = 0, channels = 0;
        if (!stbi_is_hdr_from_memory(bytes.data(), length) ||
            !stbi_info_from_memory(bytes.data(), length, &w, &h, &channels) ||
            !HdrImageData::validSize(w, h)) {
            throw std::runtime_error("Expected 2:1 Radiance HDR up to 8192x4096: " + path.u8string());
        }

        int decodedW = 0, decodedH = 0;
        std::unique_ptr<float, decltype(&stbi_image_free)> pixels(
            stbi_loadf_from_memory(bytes.data(), length, &decodedW, &decodedH,
                &channels, 3), &stbi_image_free);
        if (!pixels || decodedW != w || decodedH != h) {
            throw std::runtime_error("HDR decode failed: " + path.u8string());
        }

        HdrImageData image;
        image.width = w;
        image.height = h;
        const auto count = static_cast<std::size_t>(w) * h * 3u;
        image.rgb.assign(pixels.get(), pixels.get() + count);
        for (float& value : image.rgb) {
            if (!std::isfinite(value) || value < 0.0f) {
                throw std::runtime_error("Invalid HDR radiance: " + path.u8string());
            }
            // Maximum finite half-float. Preserve ordinary HDR highlights.
            value = std::min(value, 65504.0f);
        }
        return image;
    }

    TextureData loadRGBA8(const std::filesystem::path& path, TextureEncoding encoding, RowOrder rowOrder) {
        const auto encoded = readEncodedImage(path);

        try {
            return decodeRGBA8(encoded.data(), encoded.size(), encoding, rowOrder,
                std::numeric_limits<std::size_t>::max());
        } catch (const std::runtime_error& error) {
            throw std::runtime_error(path.u8string() + ": " + error.what());
        }
    }

    TextureData decodeRGBA8(const std::uint8_t* bytes, std::size_t size,
        TextureEncoding encoding, RowOrder rowOrder, std::size_t maxDecodedBytes) {
        if (!bytes || !size || size > std::numeric_limits<int>::max()) {
            throw std::runtime_error("Invalid encoded image size");
        }
        const int length = static_cast<int>(size);
        int width = 0;
        int height = 0;
        if (!stbi_info_from_memory(bytes, length, &width, &height, nullptr)) {
            throw std::runtime_error("Invalid image header");
        }
        const auto expected = TextureData::byteCountFor(width, height);
        if (!expected || expected > maxDecodedBytes) {
            throw std::runtime_error("Image dimensions exceed decode budget");
        }

        TextureData result;
        result.encoding = encoding;

        using DecodedImage = std::unique_ptr<stbi_uc, decltype(&stbi_image_free)>;

        DecodedImage decoded(
            stbi_load_from_memory(
                bytes, length,
                &result.width,
                &result.height,
                nullptr,
                STBI_rgb_alpha
            ),
            &stbi_image_free
        );

        if (!decoded || result.width != width || result.height != height) {
            throw std::runtime_error("Image decoding failed");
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