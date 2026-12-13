#include "mage/render/Camera.h"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cassert>
#include <cmath>

namespace mage {
	Camera::Camera(const glm::vec3& position) : m_Position(position) {
		updateCameraVectors();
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

	void Camera::move(float forward, float right, float deltaTime) {
		glm::vec3 direction = m_Front * forward + m_Right * right;

		// avoid normalizing a zero-length vector
		if (glm::dot(direction, direction) > 0.0f) {
			// normalize the direction to avoid going faster diagonally.
			direction = glm::normalize(direction);
			m_Position += direction * m_MovementSpeed * deltaTime;
		}
	}

	void Camera::processMouseMovement(float xOffset, float yOffset) {
		m_Yaw += xOffset * m_MouseSensitivity;
		m_Pitch += yOffset * m_MouseSensitivity;

		// prevent the camera from flipping vertically.
		m_Pitch = std::clamp(m_Pitch, -89.0f, 89.0f);
		updateCameraVectors();
	}

	void Camera::processMouseScroll(float yOffset) {
		m_Fov -= yOffset;

		m_Fov = std::clamp(m_Fov, 1.0f, 45.0f);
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

	void Camera::setClipPlanes(float nearPlane, float farPlane) {
		const bool valid = std::isfinite(nearPlane) && std::isfinite(farPlane) && nearPlane > 0.0f && farPlane > nearPlane;

		assert(valid);

		if (!valid) {
			return;
		}

		m_NearPlane = nearPlane;
		m_FarPlane = farPlane;
	}

	void Camera::updateCameraVectors() {
		float yaw = glm::radians(m_Yaw);
		float pitch = glm::radians(m_Pitch);

		glm::vec3 front;

		front.x = std::cos(yaw) * std::cos(pitch);
		front.y = std::sin(pitch);
		front.z = std::sin(yaw) * std::cos(pitch);

		m_Front = glm::normalize(front);

		m_Right = glm::normalize(glm::cross(m_Front, m_WorldUp));

		m_Up = glm::normalize(glm::cross(m_Right, m_Front));
	}
}