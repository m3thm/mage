#pragma once

#include <mage/core/ModelData.h>
#include <mage/render/Material.h>

#include <optional>

namespace mage {

    // Conservative factor-only query retained for callers. The renderer always
    // submits masks and evaluates their texture alpha per fragment.
    // Opaque and blend materials are always visible. A masked material is
    // visible only when its base-color alpha factor passes alphaCutoff.
    bool isModelMaterialVisible(const ModelMaterial& material) noexcept;

    // Converts glTF material factors to the current Phong material interface.
    // Renderer resolves texture handles after validating the material.
    // Returns std::nullopt for non-finite values, a negative alphaCutoff or an
    // invalid alpha mode.
    std::optional<MaterialDesc> makeModelMaterialDesc(
        const ModelMaterial& material,
        ShaderHandle shader
    ) noexcept;

}