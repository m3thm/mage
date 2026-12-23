#include <mage/core/Application.h>
#include <mage/core/Log.h>

namespace mage {
    Application::Application(const WindowDesc& desc) : m_Window(desc) {
        if (m_Window.isValid()) {
            m_Input.emplace(m_Window);
        }
    }

    bool Application::isValid() const {
        return m_Window.isValid() && m_Input.has_value();
    }

    Window& Application::getWindow() {
        return m_Window;
    }

    Input& Application::getInput() {
        return m_Input.value();
    }

    const Time& Application::getTime() const {
        return m_Time;
    }

    int Application::run(const UpdateCallback& update, const RenderCallback& render) {
        if (!isValid() || !update || !render) {
            Log::error("Invalid application or callbacks");
            return -1;
        }

        Input& input = m_Input.value();

        m_Time.resetFrameTime();

        while (!m_Window.shouldClose()) {
            m_Window.pollEvents();

            if (m_Window.shouldClose()) {
                break;
            }

            const auto size = m_Window.getFramebufferSize();

            if (m_Window.isIconified() || size.width == 0 || size.height == 0) {

                m_Window.waitEvents();
                input.clearFrameEvents();
                m_Time.resetFrameTime();

                continue;
            }

            m_Time.tick();

            update(m_Window, input, m_Time.getDeltaTime());

            input.clearFrameEvents();

            if (m_Window.shouldClose()) {
                break;
            }

            render(size);

            m_Window.swapBuffers();
        }

        return 0;
    }
}