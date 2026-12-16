#include <mage/core/AABB.h>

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

}