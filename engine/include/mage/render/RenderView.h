#pragma once

#include <mage/core/Handle.h>
#include <glm/glm.hpp>

namespace mage {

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
    };

}