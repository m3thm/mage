#pragma once

#include <mage/core/Handle.h>
#include <glm/glm.hpp>
#include <cmath>

namespace mage {

    enum class ToneMapper { Reinhard, Filmic };

    struct ColorSettings {
        ToneMapper toneMapper = ToneMapper::Reinhard;
        glm::vec3 gain{ 1.0f }; // Linear RGB, before tone mapping.
        float contrast = 1.0f;
        float saturation = 1.0f;

        bool isValid() const noexcept {
            return (toneMapper == ToneMapper::Reinhard || toneMapper == ToneMapper::Filmic) &&
                std::isfinite(contrast) && contrast >= 0 && std::isfinite(saturation) && saturation >= 0 &&
                glm::all(glm::greaterThanEqual(gain, glm::vec3(0))) && !glm::any(glm::isinf(gain));
        }
    };

    struct FogSettings {
        glm::vec3 color{ 0.55f, 0.65f, 0.8f }; // Linear HDR.
        float density = 0.0f; // Inverse world units. Zero disables fog.
        float start = 0.0f;
        float baseHeight = 0.0f;
        float heightFalloff = 0.0f; // Zero gives uniform distance fog.

        bool isValid() const noexcept {
            return std::isfinite(density) && density >= 0 && std::isfinite(start) && start >= 0 &&
                std::isfinite(baseHeight) && std::isfinite(heightFalloff) && heightFalloff >= 0 &&
                glm::all(glm::greaterThanEqual(color, glm::vec3(0))) && !glm::any(glm::isinf(color));
        }
    };

    struct RenderView {
        glm::mat4 view{ 1.0f };
        glm::mat4 projection{ 1.0f };

        glm::vec3 position{ 0.0f };

        float nearPlane = 0.05f;
        float farPlane = 150.0f;

        float timeSeconds = 0.0f;
        float exposure = 1.0f;

        CubemapHandle irradiance{};
        float diffuseIblStrength = 1.0f;
        float skyboxPreviewLod = -1.0f;
        CubemapHandle prefiltered{};
        float specularIblStrength = 1.0f;
        ColorSettings color{};
        FogSettings fog{};
    };

}