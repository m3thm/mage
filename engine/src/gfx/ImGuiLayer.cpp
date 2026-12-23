#include <mage/gfx/ImGuiLayer.h>
#include <mage/core/Log.h>
#include <mage/core/Window.h>

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <cassert>

namespace mage::gfx {
    namespace {
        // Must match the core context requested by Window:
        // OpenGL 4.1 Core on macOS, OpenGL 3.3 Core elsewhere.
#if defined(__APPLE__)
        constexpr const char* glslVersion = "#version 410 core";
#else
        constexpr const char* glslVersion = "#version 330 core";
#endif
    }

    ImGuiLayer::~ImGuiLayer() {
        shutdown();
    }

    bool ImGuiLayer::init(Window& window) {
        if (m_Initialized) {
            Log::error("Dear ImGui layer is already initialized");
            return false;
        }

        if (!window.isValid()) {
            Log::error("Cannot initialize Dear ImGui without a valid window");
            return false;
        }

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();

        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;

        ImGui::StyleColorsDark();

        if (!ImGui_ImplGlfw_InitForOpenGL(window.getNativeHandle(), true)) {
            Log::error("Failed to initialize Dear ImGui GLFW backend");
            ImGui::DestroyContext();
            return false;
        }

        if (!ImGui_ImplOpenGL3_Init(glslVersion)) {
            Log::error("Failed to initialize Dear ImGui OpenGL3 backend");
            ImGui_ImplGlfw_Shutdown();
            ImGui::DestroyContext();
            return false;
        }

        m_Initialized = true;

        Log::info("Dear ImGui initialized: ", IMGUI_VERSION);

        return true;
    }

    void ImGuiLayer::shutdown() noexcept {
        if (!m_Initialized) {
            return;
        }

        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();

        m_FrameActive = false;
        m_Initialized = false;
    }

    bool ImGuiLayer::isInitialized() const noexcept {
        return m_Initialized;
    }

    void ImGuiLayer::beginFrame() {
        assert(m_Initialized);
        assert(!m_FrameActive);

        if (!m_Initialized || m_FrameActive) {
            return;
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        m_FrameActive = true;
    }

    void ImGuiLayer::endFrame() {
        assert(m_Initialized);
        assert(m_FrameActive);

        if (!m_Initialized || !m_FrameActive) {
            return;
        }

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        m_FrameActive = false;
    }
}