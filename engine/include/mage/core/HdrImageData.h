#pragma once

#include <cstddef>
#include <vector>

namespace mage {
    struct HdrImageData {
        int width = 0;
        int height = 0;
        std::vector<float> rgb; // Interleaved, top row first, linear.

        static bool validSize(int w, int h) noexcept {
            return h > 0 && h <= 4096 && w == 2 * h;
        }

        bool isValid() const noexcept {
            return validSize(width, height) &&
                rgb.size() == static_cast<std::size_t>(width) * height * 3u;
        }
    };
}