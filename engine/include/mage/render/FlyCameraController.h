#pragma once

namespace mage {

    class Camera;
    class Input;

    class FlyCameraController {
    public:
        void update(Camera& camera, const Input& input, float deltaTime) const;

    private:
        float m_MovementSpeed = 2.5f;
        float m_MouseSensitivity = 0.1f;

        void updateOrientation(Camera& camera, const Input& input) const;
        void updateZoom(Camera& camera, const Input& input) const;

        void updateMovement(Camera& camera, const Input& input, float deltaTime) const;
    };

}