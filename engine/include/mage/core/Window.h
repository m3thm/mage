#pragma once

struct GLFWwindow;

namespace mage {

    struct WindowDesc {
        int width = 800;
        int height = 600;

        const char* title = "mage";

        bool vsync = true;
    };

    struct FramebufferSize {
        int width = 0;
        int height = 0;
    };

    class Window {
    public:
        explicit Window(const WindowDesc& desc);

        ~Window();

        Window(const Window&) = delete;
        Window& operator=(const Window&) = delete;

        Window(Window&&) = delete;
        Window& operator=(Window&&) = delete;

        bool isValid() const;

        bool shouldClose() const;
        void requestClose();

        void pollEvents() const;
        void waitEvents() const;
        void swapBuffers() const;

        bool isFocused() const;
        bool isIconified() const;

        FramebufferSize getFramebufferSize() const;
        GLFWwindow* getNativeHandle() const;

        static void* getProcAddress(const char* name);

    private:
        GLFWwindow* m_Handle = nullptr;
        bool m_GlfwInitialized = false;
    };
}