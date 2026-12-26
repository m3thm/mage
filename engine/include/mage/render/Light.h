#pragma once

#include <glm/glm.hpp>
#include <cstdint>

namespace mage {

    enum class LightType : std::int32_t {
        Directional = 0,
        Point = 1,
        Spot = 2
    };

    struct Light {
        LightType type = LightType::Directional;

        glm::vec3 position{ 0.0f };

        // Direction in which the light travels.
        glm::vec3 rayDirection{ 0.0f, -1.0f, 0.0f };

        glm::vec3 tint{ 1.0f };
        float strength = 1.0f;

        // Point and spot lights reach half strength at this distance.
        float falloffDistance = 2.0f;

        // Spotlight cone half-angles, measured from rayDirection.
        float innerHalfAngleDegrees = 18.0f;
        float outerHalfAngleDegrees = 30.0f;

        // Only directional lights can cast shadows in the current pipeline.
        bool castsShadows = false;
    };

}