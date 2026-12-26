#include "GltfImage.h"

#include <mage/assets/ImageLoader.h>
#include <cgltf.h>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace mage::GltfLoader::detail {
namespace {

    namespace fs = std::filesystem;
    constexpr std::size_t maxEncoded = 32u * 1024 * 1024;
    constexpr std::size_t maxDecoded = 128u * 1024 * 1024;

    ModelWrap wrap(int value) {
        switch (value) {
        case cgltf_wrap_mode_repeat: return ModelWrap::Repeat;
        case cgltf_wrap_mode_mirrored_repeat: return ModelWrap::MirroredRepeat;
        case cgltf_wrap_mode_clamp_to_edge: return ModelWrap::ClampToEdge;
        default: throw std::runtime_error("Invalid sampler wrap mode");
        }
    }

    ModelFilter filter(int value, bool magnifying) {
        switch (value) {
        case cgltf_filter_type_undefined: return ModelFilter::Unspecified;
        case cgltf_filter_type_nearest: return ModelFilter::Nearest;
        case cgltf_filter_type_linear: return ModelFilter::Linear;
        }
        if (magnifying) {
            throw std::runtime_error("Invalid sampler magFilter");
        }
        switch (value) {
        case cgltf_filter_type_nearest_mipmap_nearest: return ModelFilter::NearestMipNearest;
        case cgltf_filter_type_linear_mipmap_nearest: return ModelFilter::LinearMipNearest;
        case cgltf_filter_type_nearest_mipmap_linear: return ModelFilter::NearestMipLinear;
        case cgltf_filter_type_linear_mipmap_linear: return ModelFilter::LinearMipLinear;
        default: throw std::runtime_error("Invalid sampler minFilter");
        }
    }

    std::vector<std::uint8_t> base64(std::string_view text) {
        constexpr std::string_view alphabet =
            "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        if (text.empty() || text.size() % 4 || text.size() > ((maxEncoded + 2) / 3) * 4) {
            throw std::runtime_error("Invalid base64 image length");
        }
        const auto count = text.size() / 4 * 3 - (text.back() == '=') -
            (text[text.size() - 2] == '=');
        if (count > maxEncoded) {
            throw std::runtime_error("Oversized base64 image");
        }
        std::vector<std::uint8_t> result;
        result.reserve(count);
        unsigned bits = 0;
        unsigned available = 0;
        for (char c : text) {
            if (c == '=' && result.size() == count) {
                continue;
            }
            const auto digit = alphabet.find(c);
            if (digit == std::string_view::npos || result.size() == count) {
                throw std::runtime_error("Invalid base64 image");
            }
            bits = (bits << 6) | static_cast<unsigned>(digit);
            available += 6;
            if (available >= 8) {
                available -= 8;
                result.push_back(static_cast<std::uint8_t>(bits >> available));
            }
        }
        if (result.size() != count || (bits & ((1u << available) - 1u))) {
            throw std::runtime_error("Invalid base64 image padding");
        }
        return result;
    }

    std::vector<std::uint8_t> externalImage(const fs::path& model, std::string uri) {
        if (uri.empty() || uri.size() > 4096 || uri.find_first_of("?#") != std::string::npos) {
            throw std::runtime_error("Unsupported external image URI");
        }
        for (std::size_t i = 0; i < uri.size(); ++i) {
            if (uri[i] == '%' && (i + 2 >= uri.size() ||
                !std::isxdigit(static_cast<unsigned char>(uri[i + 1])) ||
                !std::isxdigit(static_cast<unsigned char>(uri[i + 2])))) {
                throw std::runtime_error("Invalid image URI escape");
            }
        }
        uri.resize(cgltf_decode_uri(uri.data()));
        if (uri.find_first_of(":\\") != std::string::npos || uri.find('\0') != std::string::npos) {
            throw std::runtime_error("Unsafe external image URI");
        }
        const auto relative = fs::u8path(uri);
        if (relative.has_root_path()) {
            throw std::runtime_error("Expected a relative image URI");
        }
        const auto root = fs::canonical(model).parent_path();
        const auto path = fs::weakly_canonical(root / relative);
        const auto local = path.lexically_relative(root);
        if (local.empty() || *local.begin() == ".." || !fs::is_regular_file(path)) {
            throw std::runtime_error("Missing image or outside model directory: " + uri);
        }
        std::ifstream input(path, std::ios::binary | std::ios::ate);
        const std::streamoff length = input.tellg();
        if (length <= 0 || length > static_cast<std::streamoff>(maxEncoded)) {
            throw std::runtime_error("Invalid external image size: " + uri);
        }
        std::vector<std::uint8_t> bytes(static_cast<std::size_t>(length));
        input.seekg(0);
        if (!input.read(reinterpret_cast<char*>(bytes.data()), length)) {
            throw std::runtime_error("Cannot read image: " + uri);
        }
        return bytes;
    }

}

    ModelSampler readSampler(const cgltf_sampler* sampler) {
        if (!sampler) {
            return {};
        }
        return { wrap(sampler->wrap_s), wrap(sampler->wrap_t),
            filter(sampler->min_filter, false), filter(sampler->mag_filter, true) };
    }

    ModelImage readImage(const cgltf_image& image, const fs::path& model,
        std::size_t remainingBytes) {
        if ((image.uri != nullptr) == (image.buffer_view != nullptr)) {
            throw std::runtime_error("Expected exactly one image URI or bufferView");
        }
        std::string_view mime = image.mime_type ? image.mime_type : "";
        std::vector<std::uint8_t> storage;
        const std::uint8_t* bytes = nullptr;
        std::size_t size = 0;
        if (const auto* view = image.buffer_view) {
            if (mime.empty() || !view->buffer || !view->buffer->data || view->stride ||
                view->offset > view->buffer->size || view->size > view->buffer->size - view->offset) {
                throw std::runtime_error("Invalid image bufferView or missing mimeType");
            }
            bytes = cgltf_buffer_view_data(view);
            size = view->size;
        } else {
            const std::string_view uri(image.uri);
            if (uri.substr(0, 5) == "data:") {
                const auto split = uri.find(";base64,");
                if (split == uri.npos) {
                    throw std::runtime_error("Expected a base64 image data URI");
                }
                const auto type = uri.substr(5, split - 5);
                if (type.empty() || (image.mime_type && mime != type)) {
                    throw std::runtime_error("Inconsistent image MIME types");
                }
                mime = type;
                storage = base64(uri.substr(split + 8));
            } else {
                storage = externalImage(model, image.uri);
            }
            bytes = storage.data();
            size = storage.size();
        }

        if (!bytes || size > maxEncoded || size < 3) {
            throw std::runtime_error("Invalid encoded image size");
        }
        const bool png = size >= 8 && std::memcmp(bytes, "\x89PNG\r\n\x1a\n", 8) == 0;
        const bool jpeg = bytes[0] == 255 && bytes[1] == 216 && bytes[2] == 255;
        if ((!png && !jpeg) || ((!mime.empty() || image.mime_type) &&
            mime != (png ? "image/png" : "image/jpeg"))) {
            throw std::runtime_error("Expected PNG or JPEG matching image MIME type");
        }

        // No gamma conversion. The material binding chooses the GPU encoding later.
        auto rgba = ImageLoader::decodeRGBA8(bytes, size, TextureEncoding::Linear,
            ImageLoader::RowOrder::TopFirst, std::min(maxDecoded, remainingBytes));
        return { rgba.width, rgba.height, std::move(rgba.pixels) };
    }
}
