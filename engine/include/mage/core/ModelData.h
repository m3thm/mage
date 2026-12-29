#pragma once

#include <mage/core/MeshData.h>
#include <mage/core/TextureData.h>

#include <glm/glm.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <cmath>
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

    struct ModelSkin {
        std::vector<std::size_t> joints;
        std::vector<glm::mat4> inverseBind;
    };

    struct ModelNode {
        std::string name;
        std::optional<std::size_t> parent;
        glm::mat4 local{ 1.0f };
        glm::mat4 world{ 1.0f };
        std::optional<std::size_t> mesh;
        std::optional<std::size_t> skin{};
        std::optional<glm::vec3> translation{};
        std::optional<glm::vec4> rotation{}; // glTF xyzw
        std::optional<glm::vec3> scale{};
    };

    inline bool validateModelNodes(const std::vector<ModelNode>& nodes,
        std::size_t meshCount) noexcept {
        const auto affine = [](const glm::mat4& matrix) {
            for (int c = 0; c < 4; ++c)
                for (int r = 0; r < 4; ++r)
                    if (!std::isfinite(matrix[c][r])) return false;
            return matrix[0][3] == 0 && matrix[1][3] == 0 &&
                matrix[2][3] == 0 && matrix[3][3] == 1;
            };
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            const auto& n = nodes[i];
            if ((n.parent && *n.parent >= i) || (n.mesh && *n.mesh >= meshCount))
                return false;
            if (!affine(n.local) || !affine(n.world)) return false;
            const glm::mat4 expected = n.parent ? nodes[*n.parent].world * n.local : n.local;
            for (int c = 0; c < 4; ++c) {
                for (int r = 0; r < 4; ++r) {
                    const float x = expected[c][r];
                    if (!std::isfinite(x) ||
                        std::abs(n.world[c][r] - x) > 1e-5f * (1.0f + std::abs(x)))
                        return false;
                }
            }
        }
        return true;
    }

    struct ModelData {
        std::vector<ModelMesh> meshes;
        std::vector<ModelNode> nodes;
        std::vector<ModelMaterial> materials;
        std::vector<ModelImage> images;
        std::vector<ModelTexture> textures;
        std::vector<ModelSkin> skins;
    };

}