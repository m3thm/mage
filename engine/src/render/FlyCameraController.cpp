#include <mage/render/FlyCameraController.h>
#include <mage/render/Camera.h>
#include <mage/core/Input.h>

#include <algorithm>
#include <cmath>

namespace mage {
    void FlyCameraController::applyPointerRotation(Camera& camera, const Input& input) const {
        const auto pointer = input.getMouseDelta();

        if (pointer.x == 0.0f && pointer.y == 0.0f) {
            return;
        }

        const glm::vec3 verticalAxis(0.0f, 1.0f, 0.0f);

        const float elevation = std::asin(std::clamp(glm::dot(camera.getFront(), verticalAxis), -1.0f, 1.0f));

        const float limit = glm::radians(85.0f);

        const float requestedElevation = elevation + pointer.y * m_TurnRate;

        const float elevationChange = std::clamp(requestedElevation, -limit, limit) - elevation;

        const glm::quat headingTurn = glm::angleAxis(-pointer.x * m_TurnRate, verticalAxis);

        const glm::quat elevationTurn = glm::angleAxis(elevationChange, glm::vec3(1.0f, 0.0f, 0.0f));

        camera.setRotation(headingTurn * camera.getRotation() * elevationTurn);
    }

    void FlyCameraController::applyTranslation(Camera& camera, const Input& input, float deltaTime) const {
        const glm::vec3 localMotion(
            static_cast<float>(input.held(Key::D)) -
            static_cast<float>(input.held(Key::A)),
            0.0f,
            static_cast<float>(input.held(Key::S)) -
            static_cast<float>(input.held(Key::W))
        );

        const float magnitudeSquared = glm::dot(localMotion, localMotion);

        if (magnitudeSquared == 0.0f) {
            return;
        }

        const glm::vec3 worldMotion = camera.getRotation() * glm::normalize(localMotion);

        camera.setPosition(camera.getPosition() + worldMotion * (m_TravelRate * deltaTime));
    }

    void FlyCameraController::adjustLens(Camera& camera, const Input& input) const {
        const float scroll = input.getScrollDelta().y;

        if (scroll == 0.0f) {
            return;
        }

        constexpr float degreesPerScrollUnit = 2.5f;

        camera.setFov(std::clamp(camera.getFov() - scroll * degreesPerScrollUnit, 25.0f, 70.0f));
    }

    void FlyCameraController::update(Camera& camera, const Input& input, float deltaTime) const {
        if (!input.isFocused()) {
            return;
        }

        applyPointerRotation(camera, input);
        applyTranslation(camera, input, deltaTime);
        adjustLens(camera, input);
    }
}