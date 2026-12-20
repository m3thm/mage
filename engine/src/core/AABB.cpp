#include <mage/core/AABB.h>
#include <cassert>

namespace mage {

    bool AABB::isValid() const {
        for (int axis = 0; axis < 3; ++axis) {
            if (!std::isfinite(minimum[axis]) || !std::isfinite(maximum[axis]) || minimum[axis] > maximum[axis]) {
                return false;
            }
        }

        return true;
    }

    void AABB::expand(const glm::vec3& point) {
        for (int axis = 0; axis < 3; ++axis) {
            if (!std::isfinite(point[axis])) {
                throw std::invalid_argument("Cannot expand bounds with a non-finite point");
            }
        }

        minimum = glm::min(minimum, point);
        maximum = glm::max(maximum, point);
    }

    glm::vec3 AABB::center() const {
        assert(isValid());

        return minimum * 0.5f + maximum * 0.5f;
    }

    glm::vec3 AABB::halfExtents() const {
        assert(isValid());

        return maximum * 0.5f - minimum * 0.5f;
    }

    AABB AABB::transformed(const glm::mat4& world) const {
        if (!isValid()) {
            return {};
        }

        // Reject non-finite transformation matrices.
        for (int column = 0; column < 4; ++column) {
            for (int row = 0; row < 4; ++row) {
                if (!std::isfinite(world[column][row])) {
                    return {};
                }
            }
        }

        // A world transformation must be affine.
        if (world[0][3] != 0.0f || world[1][3] != 0.0f || world[2][3] != 0.0f || world[3][3] != 1.0f) {
            return {};
        }

        AABB result;

        for (unsigned int corner = 0; corner < 8; ++corner) {
            const glm::vec3 localPoint{
                (corner & 1u) ? maximum.x : minimum.x,
                (corner & 2u) ? maximum.y : minimum.y,
                (corner & 4u) ? maximum.z : minimum.z
            };

            const glm::vec4 worldPoint = world * glm::vec4(localPoint, 1.0f);

            if (!std::isfinite(worldPoint.x) || !std::isfinite(worldPoint.y) || !std::isfinite(worldPoint.z)) {
                return {};
            }

            result.expand(glm::vec3(worldPoint));
        }

        return result;
    }
}