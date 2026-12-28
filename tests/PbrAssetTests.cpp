#include <mage/assets/GltfLoader.h>
#include <mage/render/ModelMaterial.h>
#include <filesystem>
#include <iostream>
#include <stdexcept>

namespace {
    void require(bool ok, const char* message) {
        if (!ok) throw std::runtime_error(message);
    }
}

int main(int argc, char** argv) {
    using namespace mage;
    try {
        require(argc == 2, "Expected model directory");
        const std::filesystem::path dir(argv[1]);
        const auto helmet = GltfLoader::load(dir / "DamagedHelmet.glb");
        const auto& h = helmet.materials.at(0);
        require(h.normalTexture && h.normalTexture->encoding == TextureEncoding::Linear &&
            h.baseColorTexture && h.baseColorTexture->encoding == TextureEncoding::SRGB &&
            h.metallicRoughnessTexture && h.occlusionTexture, "Helmet maps");

        const auto vase = GltfLoader::load(dir / "GlassVaseFlowers_single.glb");
        require(vase.meshes.size() == 2 && vase.nodes.size() == 2, "Expected one flower and vase pair");
        const auto material = [&](std::size_t index) {
            const auto& node = vase.nodes.at(index);
            const auto& prim = vase.meshes.at(node.mesh.value()).primitives.at(0);
            return makeModelMaterialDesc(vase.materials.at(prim.material.value()), ShaderHandle{ 5u, 2u }).value();
            };
        require(vase.nodes[0].name == "Flowers1" && vase.nodes[1].name == "GlassAlpha",
            "Vase node names");
        const auto flowers = material(0);
        const auto glass = material(1);
        require(flowers.state.blend == BlendMode::AlphaTest &&
            flowers.state.cull == CullMode::None && flowers.params.alphaCutoff == 0.5f,
            "Flowers must be double-sided cutouts");
        require(glass.state.blend == BlendMode::AlphaBlend &&
            glass.params.baseColor.a > 0 && glass.params.baseColor.a < 1, "Expected blended glass");

        const auto floor = GltfLoader::load(dir / "floor" / "floor.gltf");
        const auto& f = floor.materials.at(0);
        require(f.normalTexture && f.baseColorTexture && f.occlusionTexture &&
            f.metallicRoughnessTexture && f.occlusionTexture->texture == f.metallicRoughnessTexture->texture,
            "Expected tiled floor with shared ORM");
        const auto& tex = floor.textures.at(f.occlusionTexture->texture);
        require(tex.sampler.wrapS == ModelWrap::Repeat && tex.sampler.wrapT == ModelWrap::Repeat,
            "Floor texture must repeat");
        bool repeat = false;
        for (const auto& v : floor.meshes.at(0).primitives.at(0).mesh.vertices)
            repeat |= v.uv.x > 1.0f || v.uv.y > 1.0f;
        require(repeat, "Expected tiled UVs");
    }
    catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}