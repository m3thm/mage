#pragma once

#include <mage/core/Window.h>
#include <mage/core/Input.h>
#include <mage/core/Time.h>

#include <functional>
#include <optional>

namespace mage {

    class Application {
    public:
        /*
        std::function is a callable wrapper. It can store a function, lambda or another compatible callable object.
        The signature describes a function that:
        - Returns nothing.
        - Receives a window.
        - Receives read-only input state.
        - Receives delta time.
        The application doesn't need to know which particular function it will execute.
        This allows different games to supply different update and rendering functions while using the same application loop.
        */
        using UpdateCallback = std::function<void(Window&, const Input&, float)>;

        using RenderCallback = std::function<void(FramebufferSize)>;

        explicit Application(const WindowDesc& desc);

        bool isValid() const;

        Window& getWindow();
        Input& getInput();
        const Time& getTime() const;

        int run(const UpdateCallback& update, const RenderCallback& render);

    private:
        Window m_Window;
        /*
        the Input constructor requires a valid window.
        However, window creation can fail. If an ordinary Input member was declared and constructed unconditionally, 
        we could attempt to register callbacks against an invalid window.
        std::optional allows to defer constructing the object until we know the window is valid.
        Importantly, it can construct our non-movable Input directly in its own storage using emplace().
        */
        std::optional<Input> m_Input;
        Time m_Time;
    };

}