#pragma once

#include <mage/core/Transform.h>

namespace mage {

    class Camera {
    public:
        explicit Camera(
            const glm::vec3& position = glm::vec3(0.0f)
        );

        glm::mat4 getViewMatrix() const;
        glm::mat4 getProjectionMatrix(float aspectRatio) const;

        glm::vec3 getPosition() const;
        glm::quat getRotation() const;

        glm::vec3 getFront() const;
        glm::vec3 getRight() const;
        glm::vec3 getUp() const;

        void setPosition(const glm::vec3& position);
        void setRotation(const glm::quat& rotation);

        float getFov() const;
        float getNearPlane() const;
        float getFarPlane() const;

        void setFov(float degrees);
        void setClipPlanes(float nearDistance, float farDistance);

    private:
        Transform m_Pose;

        float m_VerticalFov = 50.0f;
        float m_NearDistance = 0.05f;
        float m_FarDistance = 150.0f;
    };

}