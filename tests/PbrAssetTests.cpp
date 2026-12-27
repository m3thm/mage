#include <mage/assets/GltfLoader.h>
#include <mage/render/ModelMaterial.h>

#include <cmath>
#include <exception>
#include <filesystem>
#include <iostream>
#include <stdexcept>

namespace {
    bool nearValue(float x, float y) {
        return std::fabs(x - y) < 1e-5f;
    }

    void require(bool ok, const char* message) {
        if (!ok) throw std::runtime_error(message);
    }
}

int main(int argc, char** argv) {
    using namespace mage;
    try {
        require(argc == 2, "Expected the source models directory");
        const std::filesystem::path models(argv[1]);
        const ShaderHandle shader{ 5u, 2u };
        const auto crystal = GltfLoader::load(models / "crystal_cluster.gltf");
        bool teal = false;
        bool glass = false;
        bool pedestal = false;
        for (const auto& material : crystal.materials) {
            const auto desc = makeModelMaterialDesc(material, shader);
            require(desc.has_value(), "Invalid crystal material");
            const auto& p = desc->params;
            if (material.normalTexture) {
                require(material.normalTexture->encoding == TextureEncoding::Linear &&
                    material.baseColorTexture &&
                    material.baseColorTexture->encoding == TextureEncoding::SRGB,
                    "Teal crystal texture encoding changed");
                require(nearValue(p.normalScale, 0.75f) &&
                    nearValue(p.metallic, 0.15f) && nearValue(p.roughness, 0.16f) &&
                    nearValue(p.emissive.z, 0.035f),
                    "Teal crystal factors changed");
                teal = true;
            }
            if (material.alphaMode == ModelAlphaMode::Blend) {
                require(desc->state.blend == BlendMode::AlphaBlend &&
                    desc->state.cull == CullMode::None &&
                    nearValue(p.baseColor.a, 0.42f) && nearValue(p.roughness, 0.08f),
                    "Glass shard blend state or factors changed");
                glass = true;
            }
            if (!material.metallicRoughnessTexture &&
                nearValue(p.metallic, 0.0f) && nearValue(p.roughness, 0.78f) &&
                desc->state.blend == BlendMode::Opaque) {
                pedestal = true;
            }
        }
        require(teal && glass && pedestal, "Missing crystal regression material");

        const auto lattice = GltfLoader::load(models / "sun_lattice.gltf");
        bool mask = false;
        for (const auto& material : lattice.materials) {
            if (material.alphaMode != ModelAlphaMode::Mask) continue;
            const auto desc = makeModelMaterialDesc(material, shader);
            require(desc && desc->state.blend == BlendMode::AlphaTest &&
                desc->state.cull == CullMode::None &&
                nearValue(desc->params.alphaCutoff, 0.5f) &&
                nearValue(desc->params.metallic, 0.65f) &&
                nearValue(desc->params.roughness, 0.45f),
                "Brass screen mask or PBR factors changed");
            mask = true;
        }
        require(mask, "Missing lattice mask");
    }
    catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}