#include <mage/core/Transform.h>

#include <cmath>
#include <stdexcept>

namespace mage {
    glm::vec3 Transform::getPosition() const {
        return m_Position;
    }

    glm::quat Transform::getRotation() const {
        return m_Rotation;
    }

    glm::vec3 Transform::getScale() const {
        return m_Scale;
    }

    static bool isFiniteVector(const glm::vec3& value) {
        return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
    }

    void Transform::setPosition(const glm::vec3& position) {
        if (!isFiniteVector(position)) {
            throw std::invalid_argument("Invalid transform position");
        }

        m_Position = position;
        m_Dirty = true;
    }

    void Transform::setRotation(const glm::quat& rotation) {
        const float magnitudeSquared = glm::dot(rotation, rotation);

        if (!std::isfinite(magnitudeSquared) || magnitudeSquared <= 1e-8f) {
            throw std::invalid_argument("Invalid transform rotation");
        }

        m_Rotation = glm::normalize(rotation);
        m_Dirty = true;
    }

    void Transform::setScale(const glm::vec3& scale) {
        constexpr float minimumMagnitude = 1e-6f;

        if (!isFiniteVector(scale) ||
            std::abs(scale.x) < minimumMagnitude ||
            std::abs(scale.y) < minimumMagnitude ||
            std::abs(scale.z) < minimumMagnitude) {
            throw std::invalid_argument("Invalid transform scale");
        }

        m_Scale = scale;
        m_Dirty = true;
    }

    glm::mat4 Transform::getMatrix() const {
        if (m_Dirty) {
            m_CachedMatrix = glm::mat4_cast(m_Rotation);

            m_CachedMatrix[0] *= m_Scale.x;
            m_CachedMatrix[1] *= m_Scale.y;
            m_CachedMatrix[2] *= m_Scale.z;

            m_CachedMatrix[3] = glm::vec4(m_Position, 1.0f);

            m_Dirty = false;
        }

        return m_CachedMatrix;
    }
}