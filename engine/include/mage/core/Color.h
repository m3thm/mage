#pragma once

#include <glm/glm.hpp>

#include <cmath>

namespace mage::color {

    // Converts an authored sRGB colour component to linear light.
    inline float srgbToLinear(float value) noexcept {
        if (value <= 0.04045f) {
            return value / 12.92f;
        }

        return std::pow((value + 0.055f) / 1.055f, 2.4f);
    }

    inline glm::vec3 srgbToLinear(const glm::vec3& value) noexcept {
        return glm::vec3(srgbToLinear(value.x), srgbToLinear(value.y), srgbToLinear(value.z));
    }

    // Alpha is coverage, not a colour component, so it is preserved.
    inline glm::vec4 srgbToLinear(const glm::vec4& value) noexcept {
        return glm::vec4(srgbToLinear(glm::vec3(value)), value.w);
    }

}