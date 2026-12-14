#include <mage/render/Camera.h>

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <stdexcept>

namespace mage {
    Camera::Camera(const glm::vec3& position) {
        m_Pose.setPosition(position);
    }

    glm::vec3 Camera::getPosition() const {
        return m_Pose.getPosition();
    }

    glm::quat Camera::getRotation() const {
        return m_Pose.getRotation();
    }

    void Camera::setPosition(const glm::vec3& position) {
        m_Pose.setPosition(position);
    }

    void Camera::setRotation(const glm::quat& rotation) {
        m_Pose.setRotation(rotation);
    }

    glm::vec3 Camera::getFront() const {
        return getRotation() * glm::vec3(0.0f, 0.0f, -1.0f);
    }

    glm::vec3 Camera::getRight() const {
        return getRotation() * glm::vec3(1.0f, 0.0f, 0.0f);
    }

    glm::vec3 Camera::getUp() const {
        return getRotation() * glm::vec3(0.0f, 1.0f, 0.0f);
    }

    glm::mat4 Camera::getViewMatrix() const {
        const glm::quat inverseOrientation = glm::conjugate(getRotation());

        const glm::vec3 inverseTranslation = inverseOrientation * (-getPosition());

        glm::mat4 worldToCamera = glm::mat4_cast(inverseOrientation);

        worldToCamera[3] = glm::vec4(inverseTranslation, 1.0f);

        return worldToCamera;
    }

    glm::mat4 Camera::getProjectionMatrix(float aspectRatio) const {
        if (!std::isfinite(aspectRatio) || aspectRatio <= 0.0f) {
            throw std::invalid_argument("Invalid projection aspect ratio");
        }

        return glm::perspective(glm::radians(m_VerticalFov), aspectRatio, m_NearDistance, m_FarDistance);
    }

    float Camera::getFov() const {
        return m_VerticalFov;
    }

    float Camera::getNearPlane() const {
        return m_NearDistance;
    }

    float Camera::getFarPlane() const {
        return m_FarDistance;
    }

    void Camera::setFov(float degrees) {
        if (!std::isfinite(degrees) || degrees <= 0.0f || degrees >= 180.0f) {
            throw std::invalid_argument("Invalid field of view");
        }

        m_VerticalFov = degrees;
    }

    void Camera::setClipPlanes(float nearDistance, float farDistance) {
        if (!std::isfinite(nearDistance) || !std::isfinite(farDistance) || nearDistance <= 0.0f || farDistance <= nearDistance) {
            throw std::invalid_argument("Invalid clipping range");
        }

        m_NearDistance = nearDistance;
        m_FarDistance = farDistance;
    }

}