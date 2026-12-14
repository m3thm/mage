#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace mage {

    class Transform {
    public:
        Transform() = default;

        glm::vec3 getPosition() const;
        glm::quat getRotation() const;
        glm::vec3 getScale() const;

        void setPosition(const glm::vec3& position);
        void setRotation(const glm::quat& rotation);
        void setScale(const glm::vec3& scale);

        glm::mat4 getMatrix() const;

    private:
        glm::vec3 m_Position{ 0.0f };
        glm::quat m_Rotation{ 1.0f, 0.0f, 0.0f, 0.0f };
        glm::vec3 m_Scale{ 1.0f };

        mutable glm::mat4 m_CachedMatrix{ 1.0f };
        mutable bool m_Dirty = true;
    };

}