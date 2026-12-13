#include <mage/core/Window.h>
#include <mage/core/Log.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

namespace mage {
    static void glfwErrorCallback(int error, const char* description) {
        Log::error("GLFW [", error, "]: ", description);
    }

    Window::Window(const WindowDesc& desc) {
        glfwSetErrorCallback(glfwErrorCallback);

        if (!glfwInit()) {
            Log::error("Failed to initialize GLFW");
            return;
        }

        m_GlfwInitialized = true;

        glfwDefaultWindowHints();

        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    #if defined(__APPLE__)

        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);

    #else

        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);

    #ifndef NDEBUG

        glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GLFW_TRUE);

    #endif

    #endif
        m_Handle = glfwCreateWindow(desc.width, desc.height, desc.title, nullptr, nullptr);

        if (!m_Handle) {
            Log::error("Failed to create window");
            return;
        }

        glfwMakeContextCurrent(m_Handle);

        if (glfwGetCurrentContext() != m_Handle) {
            Log::error("Failed to make context current");

            glfwDestroyWindow(m_Handle);
            m_Handle = nullptr;

            return;
        }

        glfwSwapInterval(desc.vsync ? 1 : 0);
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