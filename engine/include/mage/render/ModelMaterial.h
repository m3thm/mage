#pragma once

#include <mage/core/ModelData.h>
#include <mage/render/Material.h>

#include <optional>

namespace mage {

    // Preserve glTF metallic-roughness factors with or without a texture.
    // ResourceManager resolves texture handles after validating the material.
    // Reject non-finite values, invalid occlusion strength, negative alpha
    // cutoff and unsupported alpha modes.
    bool isModelMaterialVisible(const ModelMaterial& material) noexcept;

    // Converts glTF material factors to the metallic-roughness PBR material interface.
    // ResourceManager resolves texture handles after validating the material.
    // Returns std::nullopt for non-finite values, a negative alphaCutoff or an
    // invalid alpha mode.
    std::optional<MaterialDesc> makeModelMaterialDesc(
        const ModelMaterial& material,
        ShaderHandle shader
    ) noexcept;

}