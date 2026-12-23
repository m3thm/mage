#pragma once

#include <array>
#include <cstddef>
#include <optional>

struct GLFWwindow;

namespace mage {

    class Window;

    enum class Key {
        W,
        A,
        S,
        D,
        L,
        F1,
        F2,
        F3,
        Escape,

        Count
    };

    struct KeyState {
        bool pressed = false;
        bool held = false;
        bool released = false;
    };

    struct InputDelta {
        float x = 0.0f;
        float y = 0.0f;
    };

    class Input {
    public:
        explicit Input(Window& window);
        ~Input();

        Input(const Input&) = delete;
        Input& operator=(const Input&) = delete;

        Input(Input&&) = delete;
        Input& operator=(Input&&) = delete;

        bool pressed(Key key) const;
        bool held(Key key) const;
        bool released(Key key) const;

        InputDelta getMouseDelta() const;
        InputDelta getScrollDelta() const;

        bool isFocused() const;

        void setCursorCaptured(bool captured);

        void clearFrameEvents();

    private:
        static constexpr std::size_t keyCount = static_cast<std::size_t>(Key::Count);

        std::array<KeyState, keyCount> m_Keys{};

        GLFWwindow* m_Window = nullptr;

        bool m_Focused = false;

        struct CursorSample {
            double horizontal;
            double vertical;
        };

        std::optional<CursorSample> m_CursorSample;

        InputDelta m_MouseDelta{};
        InputDelta m_ScrollDelta{};

        const KeyState& getState(Key key) const;

        static Input* fromWindow(GLFWwindow* window);

        static void keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods);
        static void mouseCallback(GLFWwindow* window, double xPos, double yPos);
        static void scrollCallback(GLFWwindow* window, double xOffset, double yOffset);
        static void focusCallback(GLFWwindow* window, int focused);
    };

}