#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <optional>

namespace mage {
    inline bool validShadowSize(float width) noexcept {
        return width >= 1.0f && width <= 64.0f;
    }

    inline std::optional<glm::mat4> directionalShadowMatrix(
        glm::vec3 camera, const glm::mat4& view, glm::vec3 ray,
        float width, int resolution) {
        if (!validShadowSize(width) || resolution <= 0) return std::nullopt;
        // Minus row 2 of a rigid OpenGL world-to-camera matrix.
        glm::vec3 forward(-view[0][2], -view[1][2], -view[2][2]);
        const float f2 = glm::dot(forward, forward);
        const float r2 = glm::dot(ray, ray);
        if (!std::isfinite(f2) || !std::isfinite(r2) ||
            f2 < 1e-12f || r2 < 1e-12f) return std::nullopt;
        ray /= std::sqrt(r2);
        forward /= std::sqrt(f2);
        const glm::vec3 up = std::abs(ray.y) > 0.99f
            ? glm::vec3(0, 0, 1) : glm::vec3(0, 1, 0);
        glm::mat4 light = glm::lookAt(glm::vec3(0), ray, up);
        const glm::vec3 focus = camera + forward * (0.25f * width);
        const glm::vec4 q = light * glm::vec4(focus, 1.0f);
        const float step = width / static_cast<float>(resolution);
        light[3] = glm::vec4(-std::round(q.x / step) * step,
            -std::round(q.y / step) * step,
            -q.z - 32.5f, 1.0f);
        const float half = width * 0.5f;
        const auto result = glm::ortho(-half, half, -half, half, 1.0f, 64.0f) * light;
        for (int c = 0; c < 4; ++c)
            for (int row = 0; row < 4; ++row)
                if (!std::isfinite(result[c][row])) return std::nullopt;
        return result;
    }
}