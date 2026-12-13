#include <mage/core/Input.h>
#include <mage/core/Window.h>

#include <cassert>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

namespace mage {
    Input::Input(Window& window) {
        assert(window.isValid());

        m_Window = window.getNativeHandle();
        m_Focused = window.isFocused();

        assert(glfwGetWindowUserPointer(m_Window) == nullptr);

        /*
        associates the address of the current Input instance with the GLFW window.
        The assertion above it helps detect accidental registration of two independent input systems against the same window.
        */
        glfwSetWindowUserPointer(m_Window, this);

        glfwSetKeyCallback(m_Window, keyCallback);
        glfwSetCursorPosCallback(m_Window, mouseCallback);
        glfwSetScrollCallback(m_Window, scrollCallback);
        glfwSetWindowFocusCallback(m_Window, focusCallback);
    }

    Input::~Input() {
        glfwSetKeyCallback(m_Window, nullptr);
        glfwSetCursorPosCallback(m_Window, nullptr);
        glfwSetScrollCallback(m_Window, nullptr);
        glfwSetWindowFocusCallback(m_Window, nullptr);
        glfwSetWindowUserPointer(m_Window, nullptr);

        glfwSetInputMode(m_Window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
    }

    Input* Input::fromWindow(GLFWwindow* window) {
        return static_cast<Input*>(glfwGetWindowUserPointer(window));
    }

    static Key translateKey(int glfwKey) {
        switch (glfwKey) {
        case GLFW_KEY_W:      return Key::W;
        case GLFW_KEY_A:      return Key::A;
        case GLFW_KEY_S:      return Key::S;
        case GLFW_KEY_D:      return Key::D;
        case GLFW_KEY_L:      return Key::L;
        case GLFW_KEY_F1:     return Key::F1;
        case GLFW_KEY_F2:     return Key::F2;
        case GLFW_KEY_ESCAPE: return Key::Escape;

        default: return Key::Count;
        }
    }

    void Input::keyCallback(GLFWwindow* window, int key, int /*scancode*/, int action, int /*mods*/) {
        Input* input = fromWindow(window);

        if (!input || !input->m_Focused) {
            return;
        }

        const Key mappedKey = translateKey(key);

        if (mappedKey == Key::Count) {
            return;
        }

        const auto index = static_cast<std::size_t>(mappedKey);

        // We obtain a reference rather than a copy because we want to modify the original state stored inside the array.
        KeyState& state = input->m_Keys[index];

        if (action == GLFW_PRESS) {
            if (!state.held) {
                state.pressed = true;
            }

            state.held = true;
        }
        else if (action == GLFW_RELEASE) {
            if (state.held) {
                state.released = true;
            }

            state.held = false;
        }
    }

    const KeyState& Input::getState(Key key) const {
        const auto index = static_cast<std::size_t>(key);
        assert(index < m_Keys.size());
        return m_Keys[index];
    }

    bool Input::pressed(Key key) const {
        return getState(key).pressed;
    }

    bool Input::held(Key key) const {
        return getState(key).held;
    }

    bool Input::released(Key key) const {
        return getState(key).released;
    }

    void Input::mouseCallback(GLFWwindow* window, double xPos, double yPos) {
        Input* input = fromWindow(window);

        if (!input || !input->m_Focused) {
            return;
        }

        if (input->m_FirstMouse) {
            input->m_LastX = xPos;
            input->m_LastY = yPos;
            input->m_FirstMouse = false;
            return;
        }

        const double xOffset = xPos - input->m_LastX;
        const double yOffset = input->m_LastY - yPos;

        input->m_LastX = xPos;
        input->m_LastY = yPos;
        // We accumulate mouse movement instead of immediately applying it to the camera.
        input->m_MouseDelta.x += static_cast<float>(xOffset);
        input->m_MouseDelta.y += static_cast<float>(yOffset);
    }

    void Input::scrollCallback(GLFWwindow* window, double xOffset, double yOffset) {
        Input* input = fromWindow(window);

        if (!input || !input->m_Focused) {
            return;
        }

        input->m_ScrollDelta.x += static_cast<float>(xOffset);
        input->m_ScrollDelta.y += static_cast<float>(yOffset);
    }

    InputDelta Input::getMouseDelta() const {
        return m_MouseDelta;
    }

    InputDelta Input::getScrollDelta() const {
        return m_ScrollDelta;
    }

    void Input::setCursorCaptured(bool captured) {
        m_FirstMouse = true;
        m_MouseDelta = {};

        glfwSetInputMode(m_Window, GLFW_CURSOR, captured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    }

    void Input::focusCallback(GLFWwindow* window, int focused) {
        Input* input = fromWindow(window);

        if (!input) {
            return;
        }

        input->m_Focused = focused == GLFW_TRUE;
        input->m_FirstMouse = true;
        input->m_MouseDelta = {};
        input->m_ScrollDelta = {};
        input->m_Keys = {};
    }

    bool Input::isFocused() const {
        return m_Focused;
    }

    void Input::clearFrameEvents() {
        for (KeyState& state : m_Keys) {
            state.pressed = false;
            state.released = false;
        }

        m_MouseDelta = {};
        m_ScrollDelta = {};
    }


}