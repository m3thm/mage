#pragma once

#include <mage/core/AABB.h>

#include <array>
#include <optional>

namespace mage {

    class Frustum {
    public:
        static std::optional<Frustum> fromViewProjection(const glm::mat4& viewProjection);

        bool mayIntersect(const AABB& bounds) const;

    private:
        struct Plane {
            glm::dvec4 equation{};
            glm::dvec4 roundingScale{};
        };

        std::array<Plane, 6> m_Planes{};

        Frustum() = default;
    };

}