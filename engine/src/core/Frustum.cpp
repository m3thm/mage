#include <mage/core/Frustum.h>

#include <cmath>
#include <limits>

namespace mage {

    namespace {

        glm::dvec4 getRow(const glm::mat4& matrix, int row) {
            return glm::dvec4(matrix[0][row], matrix[1][row], matrix[2][row], matrix[3][row]);
        }

    }

    std::optional<Frustum> Frustum::fromViewProjection(const glm::mat4& viewProjection) {
        for (int column = 0; column < 4; ++column) {
            for (int row = 0; row < 4; ++row) {
                if (!std::isfinite(viewProjection[column][row])) {

                    return std::nullopt;
                }
            }
        }

        const std::array<glm::dvec4, 3> axes{
            getRow(viewProjection, 0),
            getRow(viewProjection, 1),
            getRow(viewProjection, 2)
        };

        const glm::dvec4 wRow = getRow(viewProjection, 3);

        Frustum result;

        for (std::size_t axis = 0; axis < axes.size(); ++axis) {

            for (std::size_t side = 0; side < 2; ++side) {

                const glm::dvec4 coefficients = side == 0 ? wRow + axes[axis] : wRow - axes[axis];

                const double normalLength = glm::length(glm::dvec3(coefficients));

                if (!std::isfinite(normalLength) ||
                    normalLength <= 0.0) {

                    return std::nullopt;
                }

                Plane& plane = result.m_Planes[axis * 2 + side];

                plane.equation = coefficients / normalLength;

                plane.roundingScale = (glm::abs(wRow) + glm::abs(axes[axis])) / normalLength;
            }
        }

        return result;
    }

    bool Frustum::mayIntersect(const AABB& bounds) const {
        if (!bounds.isValid()) {
            // Unknown bounds must not justify culling.
            return true;
        }

        const glm::dvec3 minimum(bounds.minimum);
        const glm::dvec3 maximum(bounds.maximum);

        const glm::dvec3 center = (minimum + maximum) * 0.5;

        const glm::dvec3 halfExtents = (maximum - minimum) * 0.5;

        const glm::dvec4 coordinateMagnitude(glm::max(glm::abs(minimum), glm::abs(maximum)), 1.0);

        constexpr double absoluteTolerance = 1e-5;

        constexpr double relativeTolerance = 8.0 * std::numeric_limits<float>::epsilon();

        for (const Plane& plane : m_Planes) {
            const glm::dvec3 normal(plane.equation);

            const double signedDistance = glm::dot(normal, center) + plane.equation.w;

            const double radius = glm::dot(glm::abs(normal), halfExtents);

            const double tolerance = absoluteTolerance + relativeTolerance * glm::dot(plane.roundingScale, coordinateMagnitude);

            if (signedDistance + radius < -tolerance) {
                return false;
            }
        }

        return true;
    }
}