#pragma once

#include <glm/glm.hpp>

namespace mage {
	class Camera {
	public:
		explicit Camera(const glm::vec3& position = glm::vec3(0.0f, 0.0f, 3.0f));

		glm::mat4 getViewMatrix() const;

		glm::vec3 getPosition() const;
		float getFov() const;

		// movement and orientation
		void move(float forward, float right, float deltaTime);
		void processMouseMovement(float xOffset, float yOffset);
		void processMouseScroll(float yOffset);
		glm::vec3 getFront() const;

	private:
		// camera vectors
		glm::vec3 m_Position;
		glm::vec3 m_Front{ 0.0f, 0.0f, -1.0f };
		glm::vec3 m_Right{ 1.0f, 0.0f, 0.0f };
		glm::vec3 m_Up{ 0.0f, 1.0f, 0.0f };
		glm::vec3 m_WorldUp{ 0.0f, 1.0f, 0.0f };

		// Euler angles, stored in degrees
		float m_Yaw = -90.0f;
		float m_Pitch = 0.0f;

		// Camera settings
		float m_MovementSpeed = 2.5f;
		float m_MouseSensitivity = 0.1f;
		float m_Fov = 45.0f;

		void updateCameraVectors();
	};
}