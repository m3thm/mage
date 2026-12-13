#pragma once

#include <glm/glm.hpp>

namespace mage {

    class Camera {
    public:
        explicit Camera(const glm::vec3& position = glm::vec3(0.0f, 0.0f, 3.0f));

        glm::mat4 getViewMatrix() const;
        glm::mat4 getProjectionMatrix(float aspectRatio) const;

        glm::vec3 getPosition() const;
        glm::vec3 getFront() const;
        glm::vec3 getRight() const;
        glm::vec3 getUp() const;

        float getFov() const;
        float getNearPlane() const;
        float getFarPlane() const;

        void setPosition(const glm::vec3& position);

        void setOrientation(const glm::vec3& front, const glm::vec3& upHint);

        void setFov(float fov);

        void setClipPlanes(float nearPlane, float farPlane);

    private:
        glm::vec3 m_Position;

        glm::vec3 m_Front{ 0.0f, 0.0f, -1.0f };
        glm::vec3 m_Right{ 1.0f, 0.0f, 0.0f };
        glm::vec3 m_Up{ 0.0f, 1.0f, 0.0f };

        float m_Fov = 45.0f;
        float m_NearPlane = 0.1f;
        float m_FarPlane = 100.0f;
    };

}