#pragma once

#include <mage/core/ModelData.h>
#include <mage/core/Color.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace mage {
    // First RGBA8 value that passes the material test. Zero and 256 are
    // constant masks and require no coverage correction.
    inline int maskThreshold(float factor, float cutoff) {
        for (int a = 0; a <= 255; ++a) {
            if ((static_cast<float>(a) / 255.0f) * factor >= cutoff) {
                return a;
            }
        }
        return 256;
    }

    // Choose the closest achievable coverage without splitting equal-alpha
    // texels. A histogram avoids re-scanning the image for each threshold.
    inline void preserveMaskCoverage(ModelImage& image, int threshold, double target, bool linear) {
        std::array<std::size_t, 256> bins{};
        // Sample more densely in the small levels where a single texel
        // represents a large portion of the silhouette.
        const int grid = !linear ? 1 : (image.pixels.size() <= 16384 ? 8 : 2);
        const auto alpha = [&](int x, int y) {
            const int u = std::clamp(x, 0, image.width - 1);
            const int v = std::clamp(y, 0, image.height - 1);
            return int(image.pixels[(std::size_t(v) * image.width + u) * 4 + 3]);
        };
        for (int y = 0; y < image.height; ++y) {
            for (int x = 0; x < image.width; ++x) {
                const int center = alpha(x, y);
                if (!linear) {
                    ++bins[center];
                    continue;
                }
                // Estimate coverage between texel centers with bilinear weights.
                const int unit = 2 * grid;
                for (int dy = 1 - grid; dy < grid; dy += 2) {
                    for (int dx = 1 - grid; dx < grid; dx += 2) {
                        const int u = x + (dx < 0 ? -1 : 1);
                        const int v = y + (dy < 0 ? -1 : 1);
                        const int wx = std::abs(dx);
                        const int wy = std::abs(dy);
                        const int row0 = (unit - wx) * center + wx * alpha(u, y);
                        const int row1 = (unit - wx) * alpha(x, v) + wx * alpha(u, v);
                        const int sum = (unit - wy) * row0 + wy * row1;
                        ++bins[(sum + unit * unit / 2) / (unit * unit)];
                    }
                }
            }
        }
        const double desired = target * static_cast<double>(image.pixels.size() / 4) *
            grid * grid;
        double error = std::abs(desired);
        std::size_t covered = 0;
        int boundary = 256;
        for (int a = 255; a >= 1; --a) {
            covered += bins[a];
            const double difference = std::abs(static_cast<double>(covered) - desired);
            if (difference < error || (difference == error &&
                std::abs(a - threshold) < std::abs(boundary - threshold))) {
                error = difference;
                boundary = a;
            }
        }
        const int best = boundary;
        if (best == threshold) {
            return;
        }
        for (std::size_t i = 3; i < image.pixels.size(); i += 4) {
            auto& a = image.pixels[i];
            a = static_cast<std::uint8_t>(std::min(255, (int(a) * threshold) / best));
        }
    }

    // Input is validated top-first sRGB RGBA8. Filter RGB in linear light,
    // weighting by alpha to prevent colour bleeding from transparent texels.
    inline std::vector<ModelImage> maskMipChain(const ModelImage& base, int threshold, bool linear = true) {
        std::vector<ModelImage> levels;
        if (threshold <= 0 || threshold > 255 || base.pixels.empty() ||
            base.pixels.size() != TextureData::byteCountFor(base.width, base.height)) {
            return levels;
        }
        std::size_t visible = 0;
        for (std::size_t i = 3; i < base.pixels.size(); i += 4) {
            visible += base.pixels[i] >= threshold;
        }
        const double target = double(visible) / double(base.pixels.size() / 4);
        const ModelImage* src = &base;
        while (src->width > 1 || src->height > 1) {
            ModelImage dst;
            dst.width = std::max(1, src->width / 2);
            dst.height = std::max(1, src->height / 2);
            dst.pixels.resize(TextureData::byteCountFor(dst.width, dst.height));
            for (int y = 0; y < dst.height; ++y) {
                for (int x = 0; x < dst.width; ++x) {
                    glm::vec3 rgb(0.0f);
                    float weight = 0;
                    int count = 0;
                    const auto edge = [](int i, int in, int out) {
                        return int(std::int64_t(i) * in / out);
                    };
                    for (int v = edge(y, src->height, dst.height);
                        v < edge(y + 1, src->height, dst.height); ++v) {
                        for (int u = edge(x, src->width, dst.width);
                            u < edge(x + 1, src->width, dst.width); ++u) {
                            const auto pos = (std::size_t(v) * src->width + u) * 4;
                            const float alpha = src->pixels[pos + 3];
                            for (int k = 0; k < 3; ++k) {
                                rgb[k] += color::srgbToLinear(src->pixels[pos + k] / 255.0f) * alpha;
                            }
                            weight += alpha;
                            ++count;
                        }
                    }
                    const auto pos = (std::size_t(y) * dst.width + x) * 4;
                    for (int k = 0; k < 3; ++k) {
                        const float c = weight > 0 ? rgb[k] / weight : 0.0f;
                        const float encoded = c <= 0.0031308f ? 12.92f * c :
                            1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f;
                        dst.pixels[pos + k] = static_cast<std::uint8_t>(
                            std::lround(255.0f * std::clamp(encoded, 0.0f, 1.0f)));
                    }
                    dst.pixels[pos + 3] = static_cast<std::uint8_t>(std::lround(weight / count));
                }
            }
            levels.push_back(std::move(dst));
            src = &levels.back();
        }
        for (auto& level : levels) {
            preserveMaskCoverage(level, threshold, target, linear);
        }
        return levels;
    }
}
