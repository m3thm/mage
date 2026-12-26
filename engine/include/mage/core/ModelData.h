#pragma once

#include <mage/core/MeshData.h>
#include <mage/core/TextureData.h>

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

    enum class ModelWrap { Repeat, MirroredRepeat, ClampToEdge };
    enum class ModelFilter {
        Unspecified, Nearest, Linear, NearestMipNearest, LinearMipNearest,
        NearestMipLinear, LinearMipLinear
    };

    struct ModelSampler {
        ModelWrap wrapS = ModelWrap::Repeat;
        ModelWrap wrapT = ModelWrap::Repeat;
        ModelFilter minFilter = ModelFilter::Unspecified;
        ModelFilter magFilter = ModelFilter::Unspecified;
    };

    // Raw top-first RGBA8. A shared image has no intrinsic sampling encoding.
    struct ModelImage {
        int width = 0;
        int height = 0;
        std::vector<std::uint8_t> pixels;
    };

    struct ModelTexture {
        std::size_t image = 0; // Index into ModelData::images
        ModelSampler sampler;
    };

    struct ModelTextureRef {
        std::size_t texture = 0; // Index into ModelData::textures
        int texCoord = 0;
        TextureEncoding encoding = TextureEncoding::Linear;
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
        float occlusionStrength = 1.0f;
        std::optional<ModelTextureRef> baseColorTexture;
        std::optional<ModelTextureRef> normalTexture;
        std::optional<ModelTextureRef> metallicRoughnessTexture;
        std::optional<ModelTextureRef> occlusionTexture;
        std::optional<ModelTextureRef> emissiveTexture;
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
        std::vector<ModelImage> images;
        std::vector<ModelTexture> textures;
    };

}
