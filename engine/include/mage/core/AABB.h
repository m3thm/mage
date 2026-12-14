#pragma once

#include <glm/glm.hpp>

#include <limits>
#include <cmath>
#include <stdexcept>

namespace mage {

    struct AABB {
        glm::vec3 minimum{
            std::numeric_limits<float>::infinity()
        };

        glm::vec3 maximum{
            -std::numeric_limits<float>::infinity()
        };

        bool isValid() const;

        void expand(const glm::vec3& point);
    };

}