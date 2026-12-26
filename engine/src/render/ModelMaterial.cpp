#include <mage/render/ModelMaterial.h>

#include <algorithm>
#include <cmath>

namespace mage {

    namespace {

        bool isFiniteVec3(const glm::vec3& value) noexcept {
            return std::isfinite(value.x) &&
                std::isfinite(value.y) &&
                std::isfinite(value.z);
        }

        bool isFiniteVec4(const glm::vec4& value) noexcept {
            return isFiniteVec3(glm::vec3(value)) && std::isfinite(value.w);
        }

        float clampUnit(float value) noexcept {
            return std::clamp(value, 0.0f, 1.0f);
        }

    }

    bool isModelMaterialVisible(const ModelMaterial& material) noexcept {
        switch (material.alphaMode) {
        case ModelAlphaMode::Opaque:
        case ModelAlphaMode::Blend:
            return true;
        case ModelAlphaMode::Mask:
            return std::isfinite(material.baseColorFactor.a) &&
                std::isfinite(material.alphaCutoff) &&
                material.alphaCutoff >= 0.0f &&
                material.baseColorFactor.a >= material.alphaCutoff;
        default:
            return false;
        }
    }

    std::optional<MaterialDesc> makeModelMaterialDesc(const ModelMaterial& material, ShaderHandle shader) noexcept {
        if (!isFiniteVec4(material.baseColorFactor) ||
            !isFiniteVec3(material.emissiveFactor) ||
            !std::isfinite(material.metallicFactor) ||
            !std::isfinite(material.roughnessFactor) ||
            !std::isfinite(material.occlusionStrength) ||
            material.occlusionStrength < 0.0f || material.occlusionStrength > 1.0f ||
            !std::isfinite(material.normalScale) ||
            !std::isfinite(material.alphaCutoff) ||
            material.alphaCutoff < 0.0f) {
            return std::nullopt;
        }

        MaterialDesc desc;
        desc.shader = shader;
        desc.params.baseColor = material.baseColorFactor;
        desc.params.emissive = glm::vec4(material.emissiveFactor, 0.0f);

        const float metallic = clampUnit(material.metallicFactor);
        const float roughness = clampUnit(material.roughnessFactor);
        desc.params.alphaCutoff = material.alphaCutoff;
        desc.params.normalScale = material.normalScale;
        desc.params.occlusionStrength = material.occlusionStrength;
        if (material.metallicRoughnessTexture) {
            desc.params.metallicRoughness = { metallic, roughness };
        }

        const float roughnessSquared = roughness * roughness;
        const float shininess = 2.0f / std::max(roughnessSquared * roughnessSquared, 1e-4f) - 2.0f;

        desc.params.specularStrength = 0.04f + 0.50f * metallic;
        desc.params.shininess = std::clamp(shininess, 1.0f, 2048.0f);

        desc.state.cull = material.doubleSided ? CullMode::None : CullMode::Back;

        switch (material.alphaMode) {
        case ModelAlphaMode::Opaque:
            desc.state.blend = BlendMode::Opaque;
            break;
        case ModelAlphaMode::Mask:
            desc.state.blend = BlendMode::AlphaTest;
            break;
        case ModelAlphaMode::Blend:
            desc.state.blend = BlendMode::AlphaBlend;
            break;
        default:
            return std::nullopt;
        }

        return desc;
    }

}