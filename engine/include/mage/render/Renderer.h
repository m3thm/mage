#pragma once

#include <mage/core/Skinning.h>
#include <mage/core/Handle.h>
#include <mage/render/ResourceManager.h>
#include <mage/render/QueueExecutor.h>
#include <mage/gfx/GpuMesh.h>
#include <mage/gfx/GpuTexture.h>
#include <mage/gfx/Framebuffer.h>
#include <mage/gfx/ShaderProgram.h>
#include <mage/render/Material.h>
#include <mage/render/RenderView.h>
#include <mage/render/RenderItem.h>
#include <mage/render/Light.h>
#include <mage/render/DrawCommand.h>
#include <mage/gfx/UniformBuffer.h>
#include <mage/gfx/GlState.h>
#include <mage/gfx/DebugLineRenderer.h>
#include <mage/gfx/GpuCubemap.h>
#include <mage/core/ModelData.h>
#include <mage/core/HdrImageData.h>

#include <vector>
#include <unordered_map>
#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <filesystem>

namespace mage {
    class RenderPass;
    class ShadowPass;
    class OpaquePass;

    struct ShadowSettings {
        float depthBias = 0.0012f;
        float normalBias = 0.02f;
        float boxSize = 24.0f; // Full width and height, in world units.
    };

    struct RendererStats {
        std::size_t submittedItems = 0;
        std::size_t queuedItems = 0;
        std::size_t renderedItems = 0;
        std::size_t skippedItems = 0;

        std::size_t frustumCulled = 0;

        std::size_t drawCalls = 0;
        std::size_t shaderBinds = 0;
        std::size_t materialBinds = 0;
        std::size_t meshBinds = 0;
        std::size_t stateChanges = 0;
    };

    class Renderer : private QueueExecutor {
    public:
        Renderer();
        ~Renderer();

        Renderer(const Renderer&) = delete;
        Renderer& operator=(const Renderer&) = delete;

        Renderer(Renderer&&) = delete;
        Renderer& operator=(Renderer&&) = delete;

        bool init(int sampleCount = 1);
        void shutdown() noexcept;

        ResourceManager& resources() noexcept { return m_Resources; }
        const ResourceManager& resources() const noexcept { return m_Resources; }

        // Physical image pixels. Skip rendering when the image is hidden.
        void onResize(int width, int height);
        bool setTextureOutput(bool enabled);
        // Borrowed until resize, mode change or shutdown. Read after endFrame.
        unsigned int outputTextureId() const noexcept {
            return m_TextureOutput ? m_Output.colorTextureId() : 0u;
        }
        void prepareWindowForUi(int width, int height);

        void setWireframe(bool enabled) noexcept;

        // Selects the cubemap drawn behind opaque geometry. An invalid handle clears it.
        bool setSkybox(CubemapHandle cubemap);

        // Shader-side shadow bias. Polygon offset is fixed in ShadowPass.
        bool setShadowSettings(const ShadowSettings& settings);

        ShadowSettings getShadowSettings() const noexcept {
            return m_ShadowSettings;
        }

        bool beginFrame(const RenderView& view);
        bool submitLight(const Light& light);
        bool submit(const RenderItem& item);

        // Submits every drawable primitive of every model node. Node transforms
        // are composed with rootTransform. Returns false without submitting
        // anything if the model or any transform is invalid.
        bool submitModel(
            ModelHandle model,
            const glm::mat4& rootTransform = glm::mat4{ 1.0f },
            std::uint32_t flags = RenderFlags::CastsShadow,
            const Pose* local = nullptr, bool showBounds = false);

        bool submitDebugLine(const glm::vec3& from, const glm::vec3& to, const glm::vec3& color);
        bool submitDebugBox(const AABB& bounds, const glm::vec3& color);
        bool endFrame();

        RendererStats getStats() const noexcept {
            return m_Stats;
        }

    private:
        GpuTexture m_BrdfLut;

        gfx::Framebuffer m_Output;
        bool m_TextureOutput = false;

        bool m_Initialized = false;

        UniformBuffer m_FrameUniforms;
        UniformBuffer m_LightUniforms;

        RenderView m_View;
        struct Submission : RenderItem {
            Pose palette;
            AABB bounds;
            ShaderHandle program;
        };
        std::vector<Submission> m_Items;
        UniformBuffer m_Joints;
        ShaderProgram m_SkinShadow, m_SkinMask;
        bool m_JointError = false;
        bool bindPose(const Submission& item);
        std::vector<DrawCommand> m_OpaqueQueue;
        std::vector<DrawCommand> m_TransparentQueue;
        std::vector<DrawCommand> m_ShadowQueue;
        std::vector<Light> m_Lights;

        ShadowSettings m_ShadowSettings{};
        int m_ShadowLightIndex = -1;
        glm::mat4 m_ShadowViewProjection{ 1.0f };

        ShaderProgram m_ShadowShader;
        ShaderProgram m_MaskedShadowShader;

        bool prepareShadow();
        bool buildQueues();
        void execute(const std::vector<DrawCommand>& queue, QueueKind kind, gfx::GlState& state, RendererStats& stats) override;
        void executeShadowQueue(const std::vector<DrawCommand>& queue, gfx::GlState& state, RendererStats& stats);
        bool recreateTargets(int width, int height);
        bool hasValidTargets() const noexcept;

        int m_Width = 0;
        int m_Height = 0;
        int m_SampleCount = 1;

        bool m_FrameActive = false;
        bool m_Wireframe = false;
        CubemapHandle m_SkyboxCubemap{};

        RendererStats m_Stats{};
        gfx::GlState m_GlState;
        ResourceManager m_Resources{ m_GlState };

        // Fixed execution order. The passes own their own render targets.
        std::vector<std::unique_ptr<RenderPass>> m_Passes;
        ShadowPass* m_ShadowPass = nullptr;
        OpaquePass* m_OpaquePass = nullptr;

        gfx::DebugLineRenderer m_DebugLines;
    };

}