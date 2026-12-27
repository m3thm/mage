#include <mage/render/ModelMaterial.h>
#include <mage/core/MaskMips.h>

#include <cmath>
#include <iostream>
#include <limits>

int main() {
    using namespace mage;

    int failures = 0;

    const auto expect = [&failures](bool condition, const char* name) {
        if (!condition) {
            std::cerr << "FAILED: " << name << '\n';
            ++failures;
        }
        };

    const auto near = [](float a, float b) {
        return std::fabs(a - b) <= 1e-5f;
        };

    const auto nearVec4 = [&near](const glm::vec4& a, const glm::vec4& b) {
        return near(a.x, b.x) && near(a.y, b.y) && near(a.z, b.z) && near(a.w, b.w);
        };

    const MaterialParams defaults{};
    expect(near(defaults.metallic, 0.0f) && near(defaults.roughness, 0.5f),
        "Manual materials default to moderately rough dielectrics");

    const ShaderHandle shader{ 5u, 2u };

    {
        const auto desc = makeModelMaterialDesc(ModelMaterial{}, shader);

        expect(desc.has_value(), "Default glTF material maps");

        if (desc) {
            expect(desc->shader == shader, "Shader handle preserved");
            expect(desc->state.blend == BlendMode::Opaque, "Default material is opaque");
            expect(desc->state.cull == CullMode::Back, "Default material is single-sided");
            expect(nearVec4(desc->params.baseColor, glm::vec4(1.0f)), "Default base color preserved");
            expect(nearVec4(desc->params.emissive, glm::vec4(0.0f)), "Default emissive is zero");
            expect(near(desc->params.metallic, 1.0f), "Expected metallic 1");
            expect(near(desc->params.roughness, 1.0f), "Expected roughness 1");
        }
    }

    {
        ModelMaterial material;
        material.baseColorFactor = glm::vec4(0.1f, 0.2f, 0.3f, 0.4f);
        material.emissiveFactor = glm::vec3(0.5f, 0.25f, 0.125f);
        material.metallicFactor = 0.0f;
        material.roughnessFactor = 0.5f;
        material.doubleSided = true;

        const auto desc = makeModelMaterialDesc(material, shader);

        expect(desc.has_value(), "Double-sided material maps");

        if (desc) {
            expect(desc->state.cull == CullMode::None, "Double-sided material disables culling");
            expect(desc->state.blend == BlendMode::Opaque, "Opaque material stays opaque");
            expect(nearVec4(desc->params.baseColor, material.baseColorFactor), "Base color factor copied");
            expect(nearVec4(desc->params.emissive, glm::vec4(0.5f, 0.25f, 0.125f, 0.0f)), "Emissive factor copied");
            expect(near(desc->params.metallic, 0.0f), "Expected metallic 0");
            expect(near(desc->params.roughness, 0.5f), "Expected roughness 0.5");
        }
    }

    {
        ModelMaterial material;
        material.alphaMode = ModelAlphaMode::Blend;
        material.baseColorFactor.a = 0.35f;
        material.metallicFactor = 1.0f;
        material.roughnessFactor = 0.0f;

        const auto desc = makeModelMaterialDesc(material, shader);

        expect(desc.has_value(), "Blend material maps");

        if (desc) {
            expect(desc->state.blend == BlendMode::AlphaBlend, "Blend material uses alpha blending");
            expect(desc->state.cull == CullMode::Back, "Default culling preserved for blend");
            expect(near(desc->params.baseColor.w, 0.35f), "Blend factor alpha preserved");
            expect(near(desc->params.metallic, 1.0f), "Expected metallic 1");
            expect(near(desc->params.roughness, 0.0f), "Expected roughness 0");
        }
    }

    {
        ModelMaterial material;
        material.metallicFactor = 2.0f;
        material.roughnessFactor = -1.0f;

        const auto desc = makeModelMaterialDesc(material, shader);

        expect(desc.has_value(), "Out-of-range factors remain valid and clamp");

        if (desc) {
            expect(near(desc->params.metallic, 1.0f), "Expected metallic 1");
            expect(near(desc->params.roughness, 0.0f), "Expected roughness 0");
        }
    }

    {
        ModelMaterial material;

        expect(isModelMaterialVisible(material), "Opaque material is always visible");

        material.alphaMode = ModelAlphaMode::Blend;
        material.baseColorFactor.a = 0.0f;
        expect(isModelMaterialVisible(material), "Blend material is always visible");

        material.alphaMode = ModelAlphaMode::Mask;
        material.alphaCutoff = 0.5f;
        material.baseColorFactor.a = 0.5f;
        expect(isModelMaterialVisible(material), "Masked alpha equal to cutoff is visible");

        material.baseColorFactor.a = 0.49f;
        expect(!isModelMaterialVisible(material), "Masked alpha below cutoff is hidden");

        material.baseColorFactor.a = 0.9f;
        material.alphaCutoff = 1.0f;
        expect(!isModelMaterialVisible(material), "Masked alpha below cutoff 1 is hidden");

        material.alphaCutoff = 1.5f;
        material.baseColorFactor.a = 1.0f;
        expect(!isModelMaterialVisible(material), "Cutoff above 1 hides factor alpha 1");

        material.alphaCutoff = -1.0f;
        expect(!isModelMaterialVisible(material), "Negative cutoff is never visible");

        material.alphaMode = static_cast<ModelAlphaMode>(99);
        expect(!isModelMaterialVisible(material), "Invalid alpha mode is never visible");
    }

    {
        ModelMaterial material;
        material.alphaMode = ModelAlphaMode::Mask;
        material.alphaCutoff = 1.5f;

        const auto desc = makeModelMaterialDesc(material, shader);

        expect(desc.has_value(), "Alpha cutoff above 1 remains representable");
        expect(!isModelMaterialVisible(material), "Alpha cutoff above 1 hides opaque factor alpha");
    }

    {
        const float nan = std::numeric_limits<float>::quiet_NaN();
        const float inf = std::numeric_limits<float>::infinity();

        ModelMaterial bad;
        bad.baseColorFactor.x = nan;
        expect(!makeModelMaterialDesc(bad, shader).has_value(), "NaN base color rejected");

        bad = {};
        bad.baseColorFactor.w = inf;
        expect(!makeModelMaterialDesc(bad, shader).has_value(), "Infinite base alpha rejected");

        bad = {};
        bad.emissiveFactor.z = nan;
        expect(!makeModelMaterialDesc(bad, shader).has_value(), "NaN emissive rejected");

        bad = {};
        bad.metallicFactor = nan;
        expect(!makeModelMaterialDesc(bad, shader).has_value(), "NaN metallic factor rejected");

        bad = {};
        bad.roughnessFactor = inf;
        expect(!makeModelMaterialDesc(bad, shader).has_value(), "Infinite roughness factor rejected");

        bad = {};
        bad.normalScale = inf;
        expect(!makeModelMaterialDesc(bad, shader).has_value(), "Infinite normal scale rejected");

        bad = {};
        bad.alphaCutoff = nan;
        expect(!makeModelMaterialDesc(bad, shader).has_value(), "NaN alpha cutoff rejected");

        bad = {};
        bad.alphaCutoff = -0.01f;
        expect(!makeModelMaterialDesc(bad, shader).has_value(), "Negative alpha cutoff rejected");

        bad = {};
        bad.alphaMode = static_cast<ModelAlphaMode>(99);
        expect(!makeModelMaterialDesc(bad, shader).has_value(), "Invalid alpha mode rejected");
    }

    {
        ModelMaterial mapped;
        mapped.metallicFactor = 0.65f;
        mapped.roughnessFactor = 0.25f;
        mapped.normalScale = 0.35f;
        mapped.occlusionStrength = 0.4f;
        mapped.metallicRoughnessTexture = ModelTextureRef{};
        const auto desc = makeModelMaterialDesc(mapped, shader);
        expect(desc && near(desc->params.metallic, 0.65f) &&
            near(desc->params.roughness, 0.25f),
            "Mapped material preserves the authored linear factors");
        expect(desc && near(desc->params.normalScale, 0.35f), "Normal scale reaches the shader parameters");
        expect(desc && near(desc->params.occlusionStrength, 0.4f),
            "Occlusion strength reaches material parameters");

        mapped.metallicRoughnessTexture.reset();
        const auto plain = makeModelMaterialDesc(mapped, shader);
        expect(plain && near(plain->params.metallic, 0.65f) &&
            near(plain->params.roughness, 0.25f),
            "Unmapped material preserves both factors");

        for (float strength : { -0.01f, 1.01f, std::numeric_limits<float>::quiet_NaN() }) {
            mapped.occlusionStrength = strength;
            expect(!makeModelMaterialDesc(mapped, shader), "Invalid occlusion strength rejected");
        }
    }

    {
        ModelMaterial cutout;
        cutout.alphaMode = ModelAlphaMode::Mask;
        cutout.alphaCutoff = 0.63f;
        cutout.doubleSided = true;
        const auto desc = makeModelMaterialDesc(cutout, shader);
        expect(desc && desc->state.blend == BlendMode::AlphaTest && desc->state.depthWrite &&
            desc->state.depthTest && desc->state.cull == CullMode::None &&
            near(desc->params.alphaCutoff, 0.63f), "Two-sided mask keeps depth writes and cutoff");
        expect(maskThreshold(0.5f, 0.5f) == 255 && maskThreshold(0.3f, 0.5f) == 256 &&
            maskThreshold(0.0f, 0.0f) == 0, "Mask threshold handles equality and constant masks");

        ModelImage stripe{ 4, 2,{} };
        for (int i = 0; i < 8; ++i) {
            stripe.pixels.insert(stripe.pixels.end(), { 255, 0, 0,
                static_cast<std::uint8_t>(i == 0 || i == 1 || i == 4 ? 255 : 0) });
        }
        const auto chain = maskMipChain(stripe, 210);
        expect(chain.size() == 2 && chain[0].pixels.at(3) >= 210 &&
            chain[0].pixels.at(7) == 0 && chain[1].width == 1, "Mip coverage restores a thin mask");
        expect(stripe.pixels.at(3) == 255, "Base pixels remain unchanged");
    }

    std::cout << "Failures: " << failures << '\n';

    return failures == 0 ? 0 : 1;
}