#pragma once

#include <mage/core/Handle.h>
#include <mage/gfx/RenderState.h>
#include <mage/gfx/UniformBuffer.h>

#include <glm/glm.hpp>
#include <array>
#include <cstddef>

namespace mage {

    enum class TextureSlot : std::size_t {
        BaseColor = 0,
        Normal = 1,
        MetallicRoughness = 2,
        Occlusion = 3,
        Emissive = 4,

        Count = 5
    };

    constexpr std::size_t slotIndex(TextureSlot slot) noexcept {
        return static_cast<std::size_t>(slot);
    }

    inline constexpr unsigned int ShadowMapTextureUnit = 5;
    inline constexpr unsigned int IrradianceTextureUnit = 6;
    inline constexpr unsigned int PrefilterTextureUnit = 7;
    inline constexpr unsigned int BrdfLutTextureUnit = 8;

    using MaterialTextures = std::array<TextureHandle, slotIndex(TextureSlot::Count)>;

    struct MaterialParams {
        glm::vec4 baseColor{ 1.0f };
        glm::vec4 emissive{ 0.0f };

        float metallic = 0.0f;
        float roughness = 0.5f;
        float alphaCutoff = 0.5f;
        float normalScale = 1.0f;
        float occlusionStrength = 1.0f;
    };

    struct MaterialDesc {
        ShaderHandle shader{};
        RenderState state{};
        MaterialTextures textures{};
        MaterialParams params{};
    };

    struct Material {
        MaterialDesc desc;
        UniformBuffer parameters;
        MaterialDesc source{}; // Original base shader and unexpanded texture handles.
        ShaderHandle skinnedShader{};
    };
}