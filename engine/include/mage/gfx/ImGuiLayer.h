#pragma once

namespace mage {
    class Window;
}

namespace mage::gfx {
    class ImGuiLayer {
    public:
        ImGuiLayer() = default;
        ~ImGuiLayer();

        ImGuiLayer(const ImGuiLayer&) = delete;
        ImGuiLayer& operator=(const ImGuiLayer&) = delete;

        ImGuiLayer(ImGuiLayer&&) = delete;
        ImGuiLayer& operator=(ImGuiLayer&&) = delete;

        bool init(Window& window);
        void shutdown() noexcept;

        bool isInitialized() const noexcept;

        // Starts one ImGui frame. Call once per rendered frame, before building UI.
        void beginFrame();

        // Renders the UI to the current framebuffer. Must be paired with beginFrame().
        void endFrame();

    private:
        bool m_Initialized = false;
        bool m_FrameActive = false;
    };

}