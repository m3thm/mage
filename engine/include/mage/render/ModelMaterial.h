#pragma once

#include <mage/core/ModelData.h>
#include <mage/render/Material.h>

#include <optional>

namespace mage {

    // Factor-only alpha-mask visibility until fragment discard is supported.
    // Opaque and blend materials are always visible. A masked material is
    // visible only when its base-color alpha factor passes alphaCutoff.
    bool isModelMaterialVisible(const ModelMaterial& material) noexcept;

    // Converts glTF material factors to the current Phong material interface.
    // Textures, normal mapping and true PBR shading are not represented yet.
    // Returns std::nullopt for non-finite values, a negative alphaCutoff or an
    // invalid alpha mode.
    std::optional<MaterialDesc> makeModelMaterialDesc(
        const ModelMaterial& material,
        ShaderHandle shader
    ) noexcept;

}