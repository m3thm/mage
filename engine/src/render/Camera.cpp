#include "mage/render/Camera.h"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cassert>
#include <cmath>

namespace mage {
	Camera::Camera(const glm::vec3& position) : m_Position(position) {
	}

	glm::mat4 Camera::getViewMatrix() const {
		return glm::lookAt(m_Position, m_Position + m_Front, m_Up);
	}

	glm::vec3 Camera::getPosition() const {
		return m_Position;
	}

	float Camera::getFov() const {
		return m_Fov;
	}

	glm::vec3 Camera::getFront() const
	{
		return m_Front;
	}

	glm::mat4 Camera::getProjectionMatrix(float aspectRatio) const {
		assert(std::isfinite(aspectRatio));
		assert(aspectRatio > 0.0f);

		return glm::perspective(glm::radians(m_Fov), aspectRatio, m_NearPlane, m_FarPlane);
	}

	float Camera::getNearPlane() const {
		return m_NearPlane;
	}

	float Camera::getFarPlane() const {
		return m_FarPlane;
	}

	void Camera::setPosition(const glm::vec3& position) {
		m_Position = position;
	}

	void Camera::setOrientation(const glm::vec3& front, const glm::vec3& upHint) {
		const float frontLengthSquared = glm::dot(front, front);

		const float upLengthSquared = glm::dot(upHint, upHint);

		constexpr float epsilon = 1e-8f;

		const bool valid = std::isfinite(frontLengthSquared) && std::isfinite(upLengthSquared) && frontLengthSquared > epsilon && upLengthSquared > epsilon;

		assert(valid);

		if (!valid) {
			return;
		}

		const glm::vec3 forward = glm::normalize(front);
		const glm::vec3 referenceUp = glm::normalize(upHint);

		const glm::vec3 right = glm::cross(forward, referenceUp);

		const float rightLengthSquared = glm::dot(right, right);

		assert(rightLengthSquared > epsilon);

		if (rightLengthSquared <= epsilon) {
			return;
		}

		m_Front = forward;
		m_Right = glm::normalize(right);

		m_Up = glm::normalize(glm::cross(m_Right, m_Front));
	}

	void Camera::setFov(float fov) {
		const bool valid = std::isfinite(fov) && fov > 0.0f && fov < 180.0f;

		assert(valid);

		if (!valid) {
			return;
		}

		m_Fov = fov;
	}

	glm::vec3 Camera::getRight() const {
		return m_Right;
	}

	glm::vec3 Camera::getUp() const {
		return m_Up;
	}

	void Camera::setClipPlanes(float nearPlane, float farPlane) {
		const bool valid = std::isfinite(nearPlane) && std::isfinite(farPlane) && nearPlane > 0.0f && farPlane > nearPlane;

		assert(valid);

		if (!valid) {
			return;
		}

		m_NearPlane = nearPlane;
		m_FarPlane = farPlane;
	}
}