#include <mage/core/Window.h>
#include <mage/core/Log.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

namespace mage {
    static void glfwErrorCallback(int error, const char* description) {
        Log::error("GLFW [", error, "]: ", description);
    }

    Window::Window(const WindowDesc& desc) {
        if (desc.width <= 0 || desc.height <= 0 || !desc.title) {
            Log::error("Invalid window description");
            return;
        }

        glfwSetErrorCallback(glfwErrorCallback);
        m_GlfwInitialized = glfwInit() == GLFW_TRUE;

        if (!m_GlfwInitialized) {
            Log::error("GLFW initialization failed");
            return;
        }

#if defined(__APPLE__)
        constexpr int majorVersion = 4;
        constexpr int minorVersion = 1;
        constexpr bool forwardCompatible = true;
        constexpr bool requestDebug = false;
#else
        constexpr int majorVersion = 3;
        constexpr int minorVersion = 3;
        constexpr bool forwardCompatible = false;

#ifndef NDEBUG
        constexpr bool requestDebug = true;
#else
        constexpr bool requestDebug = false;
#endif

#endif

        glfwDefaultWindowHints();

        glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_API);

        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, majorVersion);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, minorVersion);

        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, forwardCompatible ? GLFW_TRUE : GLFW_FALSE);

        glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, requestDebug ? GLFW_TRUE : GLFW_FALSE);

        auto* candidate = glfwCreateWindow(desc.width, desc.height, desc.title, nullptr, nullptr);

        if (!candidate) {
            Log::error("Window creation failed");

            glfwTerminate();
            m_GlfwInitialized = false;

            return;
        }

        glfwMakeContextCurrent(candidate);

        if (glfwGetCurrentContext() != candidate) {
            Log::error("Could not activate the window context");

            glfwDestroyWindow(candidate);
            glfwTerminate();
            m_GlfwInitialized = false;

            return;
        }

        glfwSwapInterval(desc.vsync ? 1 : 0);

        m_Handle = candidate;

        Log::info("Window created: ", desc.width, " x ", desc.height);
    }

    Window::~Window() {
        if (m_Handle) {
            glfwDestroyWindow(m_Handle);
        }

        if (m_GlfwInitialized) {
            glfwTerminate();
        }
    }

    bool Window::isValid() const {
        return m_Handle != nullptr;
    }

    bool Window::shouldClose() const {
        return glfwWindowShouldClose(m_Handle);
    }

    void Window::requestClose() {
        glfwSetWindowShouldClose(m_Handle, GLFW_TRUE);
    }

    void Window::pollEvents() const {
        glfwPollEvents();
    }

    void Window::waitEvents() const {
        glfwWaitEvents();
    }

    void Window::swapBuffers() const {
        glfwSwapBuffers(m_Handle);
    }

    bool Window::isFocused() const {
        return glfwGetWindowAttrib(m_Handle, GLFW_FOCUSED) == GLFW_TRUE;
    }

    bool Window::isIconified() const {
        return glfwGetWindowAttrib(m_Handle, GLFW_ICONIFIED) == GLFW_TRUE;
    }

    FramebufferSize Window::getFramebufferSize() const {
        FramebufferSize size;
        glfwGetFramebufferSize(m_Handle, &size.width, &size.height);

        return size;
    }

    GLFWwindow* Window::getNativeHandle() const {
        return m_Handle;
    }

    void* Window::getProcAddress(const char* name)
    {
        return reinterpret_cast<void*>(glfwGetProcAddress(name));
    }
}