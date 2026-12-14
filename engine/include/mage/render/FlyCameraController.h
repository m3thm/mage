#pragma once

namespace mage {

    class Camera;
    class Input;

    class FlyCameraController {
    public:
        void update(Camera& camera, const Input& input, float deltaTime) const;

    private:
        float m_TravelRate = 3.0f;
        float m_TurnRate = 0.002f;

        void applyPointerRotation(Camera& camera, const Input& input) const;

        void applyTranslation(Camera& camera, const Input& input, float deltaTime) const;

        void adjustLens(Camera& camera, const Input& input) const;
    };

}