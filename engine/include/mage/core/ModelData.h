#pragma once

#include <mage/core/MeshData.h>

#include <glm/glm.hpp>

#include <cstddef>
#include <optional>
#include <vector>

namespace mage {

    enum class ModelAlphaMode {
        Opaque,
        Mask,
        Blend
    };

    // Material values as authored in glTF. Factors are linear; do not apply
    // sRGB conversion to them.
    struct ModelMaterial {
        glm::vec4 baseColorFactor{ 1.0f };
        glm::vec3 emissiveFactor{ 0.0f };
        float metallicFactor = 1.0f;
        float roughnessFactor = 1.0f;
        float normalScale = 1.0f;

        ModelAlphaMode alphaMode = ModelAlphaMode::Opaque;
        float alphaCutoff = 0.5f;
        bool doubleSided = false;
    };

    struct ModelPrimitive {
        MeshData mesh;
        std::optional<std::size_t> material; // nullopt selects the glTF default material
    };

    struct ModelMesh {
        std::vector<ModelPrimitive> primitives;
    };

    struct ModelNode {
        glm::mat4 world{ 1.0f };
        std::size_t mesh = 0;
    };

    struct ModelData {
        std::vector<ModelMesh> meshes;
        std::vector<ModelNode> nodes;
        std::vector<ModelMaterial> materials;
    };

}
