#include <mage/render/FlyCameraController.h>
#include <mage/render/Camera.h>
#include <mage/core/Input.h>

#include <algorithm>
#include <cmath>

namespace mage {
    void FlyCameraController::update(Camera& camera, const Input& input, float deltaTime) const {
        if (!input.isFocused()) {
            return;
        }

        updateOrientation(camera, input);
        updateZoom(camera, input);
        updateMovement(camera, input, deltaTime);
    }

    void FlyCameraController::updateOrientation(Camera& camera, const Input& input) const {
        const auto mouseDelta = input.getMouseDelta();

        if (mouseDelta.x == 0.0f && mouseDelta.y == 0.0f) {
            return;
        }

        const glm::vec3 front = camera.getFront();

        const float horizontal = std::hypot(front.x, front.z);

        float yaw = -90.0f;

        if (horizontal > 1e-6f) {
            yaw = glm::degrees(std::atan2(front.z, front.x));
        }

        float pitch = glm::degrees(std::atan2(front.y, horizontal));

        yaw += mouseDelta.x * m_MouseSensitivity;
        pitch += mouseDelta.y * m_MouseSensitivity;

        pitch = std::clamp(pitch, -89.0f, 89.0f);

        const float yawRadians = glm::radians(yaw);
        const float pitchRadians = glm::radians(pitch);

        glm::vec3 direction;

        direction.x = std::cos(yawRadians) * std::cos(pitchRadians);

        direction.y = std::sin(pitchRadians);

        direction.z = std::sin(yawRadians) * std::cos(pitchRadians);

        camera.setOrientation(direction,glm::vec3(0.0f, 1.0f, 0.0f));
    }

    void FlyCameraController::updateZoom(Camera& camera, const Input& input) const {
        const auto scrollDelta = input.getScrollDelta();

        if (scrollDelta.y == 0.0f) {
            return;
        }

        const float fov = std::clamp(camera.getFov() - scrollDelta.y, 1.0f, 45.0f);
        camera.setFov(fov);
    }

    void FlyCameraController::updateMovement(Camera& camera, const Input& input, float deltaTime) const {
        float forward = 0.0f;
        float right = 0.0f;

        if (input.held(Key::W)) {
            forward += 1.0f;
        }

        if (input.held(Key::S)) {
            forward -= 1.0f;
        }

        if (input.held(Key::A)) {
            right -= 1.0f;
        }

        if (input.held(Key::D)) {
            right += 1.0f;
        }

        glm::vec3 direction = camera.getFront() * forward + camera.getRight() * right;

        if (glm::dot(direction, direction) > 0.0f) {
            direction = glm::normalize(direction);
            const glm::vec3 displacement = direction * m_MovementSpeed * deltaTime;
            camera.setPosition(camera.getPosition() + displacement);
        }
    }
}