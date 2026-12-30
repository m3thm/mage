#include <mage/render/ResourceManager.h>
#include <mage/core/Skinning.h>
#include <mage/render/MaterialEdit.h>
#include <mage/core/Log.h>
#include <mage/render/ModelMaterial.h>
#include <mage/render/UniformData.h>
#include <mage/core/Color.h>
#include <mage/core/MaskMips.h>
#include <mage/gfx/EnvironmentBaker.h>

#include "RenderUtils.h"
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <limits>
#include <map>
#include <tuple>
#include <memory>
#include <utility>
#include <cmath>
#include <array>
#include <cassert>

namespace mage {

    namespace {

        mage::MaterialData packMaterial(const mage::MaterialParams& params) {
            return {
                packVector(params.baseColor),
                { params.emissive.r, params.emissive.g, params.emissive.b,
                  params.occlusionStrength },
                { params.metallic, params.roughness, params.alphaCutoff,
                  params.normalScale }
            };
        }

        constexpr std::array<TextureEncoding, slotIndex(TextureSlot::Count)> textureSlotEncodings = {
            TextureEncoding::SRGB,   // BaseColor
            TextureEncoding::Linear, // Normal
            TextureEncoding::Linear, // MetallicRoughness
            TextureEncoding::Linear, // Occlusion
            TextureEncoding::SRGB    // Emissive
        };

    }

    bool ResourceManager::init() {
        m_AnisotropyLimit = GpuTexture::anisotropyLimit();
        m_Anisotropy = std::min(8.0f, m_AnisotropyLimit);
        m_Initialized = true;
        return createDefaultTextures();
    }

    bool ResourceManager::setAnisotropy(float level) {
        if (!m_Initialized || m_FrameActive || !std::isfinite(level) || level < 1.0f) return false;
        level = std::min(level, m_AnisotropyLimit);
        if (level != m_Anisotropy) {
            m_Textures.forEach([level](GpuTexture& tex) { tex.setAnisotropy(level); });
            m_Anisotropy = level;
        }
        return true;
    }

    void ResourceManager::shutdown() noexcept {
        m_FrameActive = false;
        m_Models.clear();
        m_Materials.clear();

        m_DefaultTextures = {};

        m_ShaderFamilies.clear();
        m_Shaders.clear();
        m_Cubemaps.clear();
        m_Textures.clear();
        m_Meshes.clear();

        m_Initialized = false;
    }

    const std::vector<ModelSkin>* ResourceManager::modelSkins(ModelHandle h) const noexcept {
        const auto* model = m_Models.get(h);
        return model ? &model->skins : nullptr;
    }

    const std::vector<ModelNode>* ResourceManager::modelNodes(ModelHandle handle) const noexcept {
        const auto* model = m_Models.get(handle);
        return model ? &model->nodes : nullptr;
    }

    const std::vector<ResourceManager::ModelPrimitiveResource>* ResourceManager::meshPrimitives(
        ModelHandle handle, std::size_t index) const noexcept {
        const auto* model = m_Models.get(handle);
        if (!model || index >= model->meshes.size()) return nullptr;
        return &model->meshes[index].primitives;
    }

    MeshHandle ResourceManager::createMesh(const MeshData& data) {
        if (!m_Initialized || m_FrameActive) {
            Log::error("Cannot create resources while a frame is active or the renderer is uninitialized");

            return {};
        }

        GpuMesh resource(data);

        if (!resource.isValid()) {
            return {};
        }

        return m_Meshes.add(std::move(resource));
    }

    TextureHandle ResourceManager::createTexture(const TextureData& data) {
        if (!m_Initialized || m_FrameActive) {
            Log::error("Cannot create resources while a frame is active or the renderer is uninitialized");

            return {};
        }

        GpuTexture resource(data);

        if (!resource.isValid()) {
            return {};
        }

        if (m_Anisotropy > 1.0f) resource.setAnisotropy(m_Anisotropy);
        return m_Textures.add(std::move(resource));
    }

    CubemapHandle ResourceManager::createCubemap(const CubemapData& data) {
        if (!m_Initialized || m_FrameActive) {
            Log::error("Cannot create resources while a frame is active or the renderer is uninitialized");

            return {};
        }

        GpuCubemap resource(data);

        if (!resource.isValid()) {
            return {};
        }

        return m_Cubemaps.add(std::move(resource));
    }

    CubemapHandle ResourceManager::createHdrCubemap(const HdrImageData& image, int faceSize) {
        if (!m_Initialized || m_FrameActive) {
            Log::error("Create HDR cubemaps between frames after renderer initialization");
            return {};
        }

        auto resource = gfx::EnvironmentBaker::capture(image, faceSize, m_GlState);
        if (!resource.isValid()) return {};
        return m_Cubemaps.add(std::move(resource));
    }

    CubemapHandle ResourceManager::createIrradianceCubemap(CubemapHandle source) {
        if (!m_Initialized || m_FrameActive) {
            Log::error("Bake irradiance between frames after renderer initialization");
            return {};
        }
        const auto* input = m_Cubemaps.get(source);
        if (!input) {
            Log::error("Invalid source cubemap for diffuse IBL");
            return {};
        }
        auto result = gfx::EnvironmentBaker::irradiance(*input, m_GlState);
        if (!result.isValid()) return {};
        return m_Cubemaps.add(std::move(result));
    }

    CubemapHandle ResourceManager::createPrefilteredCubemap(CubemapHandle source) {
        if (!m_Initialized || m_FrameActive) {
            Log::error("Bake specular IBL between frames after renderer initialization");
            return {};
        }

        const auto* input = m_Cubemaps.get(source);
        if (!input) {
            Log::error("Invalid source cubemap for specular IBL");
            return {};
        }

        auto result = gfx::EnvironmentBaker::prefilter(*input, m_GlState);
        if (!result.isValid()) return {};
        return m_Cubemaps.add(std::move(result));
    }

    ShaderHandle ResourceManager::createShader(const std::filesystem::path& vertexFile, const std::filesystem::path& fragmentFile) {
        if (!m_Initialized || m_FrameActive) {
            Log::error("Cannot create resources while a frame is active or the renderer is uninitialized");

            return {};
        }

        auto sources = ShaderSources::load(vertexFile, fragmentFile);
        const auto shader = buildShader(sources, false);
        if (shader.valid()) {
            auto rollback = makeScopeExit([&]() noexcept { m_Shaders.remove(shader); });
            m_ShaderFamilies.emplace(shader.index, ShaderFamily{ std::move(sources),{} });
            rollback.dismiss();
        }
        return shader;
    }

    ShaderHandle ResourceManager::buildShader(const ShaderSources& sources,
        bool normalMapped, bool alphaTested, bool skin) {
        auto vertex = withFeatures(sources.vertex, normalMapped, alphaTested);
        if (skin) vertex.insert(vertex.find('\n') + 1, "#define MAGE_SKIN 1\n");
        auto resource = ShaderProgram::fromSources(vertex,
            withFeatures(sources.fragment, normalMapped, alphaTested));
        if (skin && (!resource.isValid() ||
            !resource.connectUniformBlock("JointData", 3, MaxJoints * sizeof(glm::mat4)))) return {};

        if (!resource.isValid()) {
            return {};
        }

        if (!resource.connectUniformBlock("FrameData", FrameBinding, sizeof(FrameData)) ||
            !resource.connectUniformBlock("MaterialData", MaterialBinding, sizeof(MaterialData)) ||
            !resource.hasModelMatrix()) {
            Log::error("Shader does not satisfy renderer interface");
            return {};
        }

        const bool usesLighting = resource.hasUniformBlock("LightData");

        if (usesLighting) {
            if (!resource.connectUniformBlock("LightData", LightBinding, sizeof(LightData)) || !resource.hasNormalMatrix()) {
                Log::error("Invalid lighting shader interface");

                return {};
            }
        }

        resource.activate();
        resource.write("uBaseColorMap", static_cast<int>(slotIndex(TextureSlot::BaseColor)));

        resource.write("uEmissiveMap", static_cast<int>(slotIndex(TextureSlot::Emissive)));
        if (usesLighting) {
            if (normalMapped) {
                resource.write("uNormalMap", static_cast<int>(slotIndex(TextureSlot::Normal)));
            }
            resource.write("uMetallicRoughnessMap", static_cast<int>(slotIndex(TextureSlot::MetallicRoughness)));
            resource.write("uOcclusionMap", static_cast<int>(slotIndex(TextureSlot::Occlusion)));
            resource.write("uShadowMap", static_cast<int>(ShadowMapTextureUnit));
            resource.write("uIrradianceMap", static_cast<int>(IrradianceTextureUnit));
            resource.write("uPrefilterMap", static_cast<int>(PrefilterTextureUnit));
            resource.write("uBrdfLut", static_cast<int>(BrdfLutTextureUnit));
        }

        ShaderProgram::deactivate();

        return m_Shaders.add(std::move(resource));
    }

    void ResourceManager::destroy(MeshHandle handle) noexcept {
        assert(!m_FrameActive);

        if (!m_FrameActive) {
            m_Meshes.remove(handle);
        }
    }

    void ResourceManager::destroy(ModelHandle handle) noexcept {
        assert(!m_FrameActive);

        if (m_FrameActive) {
            return;
        }

        const auto* model = m_Models.get(handle);

        if (!model) {
            return;
        }

        for (const auto mesh : model->ownedMeshes) {
            m_Meshes.remove(mesh);
        }

        for (const auto material : model->ownedMaterials) {
            m_Materials.remove(material);
        }

        for (const auto texture : model->ownedTextures) {
            m_Textures.remove(texture);
        }

        m_Models.remove(handle);
    }

    void ResourceManager::destroy(TextureHandle handle) noexcept {
        assert(!m_FrameActive);

        if (!m_FrameActive) {
            m_Textures.remove(handle);
        }
    }

    void ResourceManager::destroy(CubemapHandle handle) noexcept {
        assert(!m_FrameActive);

        if (!m_FrameActive) {
            m_Cubemaps.remove(handle);
        }
    }

    void ResourceManager::destroy(ShaderHandle handle) noexcept {
        assert(!m_FrameActive);

        if (!m_FrameActive && m_Shaders.contains(handle)) {
            const auto family = m_ShaderFamilies.find(handle.index);
            if (family != m_ShaderFamilies.end()) {
                for (const auto variant : family->second.variants) {
                    m_Shaders.remove(variant);
                }
                m_ShaderFamilies.erase(family);
            }
            m_Shaders.remove(handle);
        }
    }

    void ResourceManager::destroy(MaterialHandle handle) noexcept {
        assert(!m_FrameActive);

        if (!m_FrameActive) {
            m_Materials.remove(handle);
        }
    }

    bool ResourceManager::isAlive(MeshHandle handle) const noexcept {
        return m_Meshes.contains(handle);
    }

    bool ResourceManager::isAlive(ModelHandle handle) const noexcept {
        return m_Models.contains(handle);
    }

    std::optional<AABB> ResourceManager::getMeshBounds(MeshHandle handle) const noexcept {
        const auto* mesh = m_Meshes.get(handle);

        if (!mesh) {
            return std::nullopt;
        }

        return mesh->getBounds();
    }

    bool ResourceManager::isAlive(TextureHandle handle) const noexcept {
        return m_Textures.contains(handle);
    }

    bool ResourceManager::isAlive(CubemapHandle handle) const noexcept {
        return m_Cubemaps.contains(handle);
    }

    bool ResourceManager::isAlive(ShaderHandle handle) const noexcept {
        return m_Shaders.contains(handle);
    }

    MaterialHandle ResourceManager::createMaterial(const MaterialDesc& desc) {
        auto next = prepareMaterial(desc);
        if (!next) return {};
        return m_Materials.add(std::move(*next));
    }

    std::optional<MaterialDesc> ResourceManager::getMaterial(MaterialHandle handle) const {
        return material_edit::read(m_Materials, handle);
    }

    bool ResourceManager::updateMaterial(MaterialHandle handle, const MaterialDesc& desc) {
        return material_edit::update(m_Materials, handle, m_FrameActive, desc,
            [this](const MaterialDesc& d) { return prepareMaterial(d); });
    }

    std::optional<Material> ResourceManager::prepareMaterial(const MaterialDesc& desc) {
        if (!m_Initialized || m_FrameActive || !material_edit::valid(desc) ||
            !m_Shaders.contains(desc.shader)) return std::nullopt;
        auto it = m_ShaderFamilies.find(desc.shader.index);
        if (it == m_ShaderFamilies.end()) return std::nullopt;

        Material resource{ desc,{}, desc };
        for (std::size_t i = 0; i < resource.desc.textures.size(); ++i) {
            auto& t = resource.desc.textures[i];
            if (t == TextureHandle{}) t = m_DefaultTextures[i];
            const auto* texture = m_Textures.get(t);
            if (!texture || texture->getEncoding() != textureSlotEncodings[i])
                return std::nullopt;
        }

        const unsigned key = material_edit::variant(resource.desc,
            m_DefaultTextures[slotIndex(TextureSlot::Normal)],
            m_Shaders.get(desc.shader)->hasNormalMatrix());
        if (key != 0u) {
            auto& family = it->second;
            auto& selected = family.variants[key];
            if (!m_Shaders.contains(selected)) {
                const auto program = buildShader(family.sources,
                    (key & 1u) != 0u, (key & 2u) != 0u);
                if (!program.valid()) return std::nullopt;
                selected = program;
            }
            resource.desc.shader = selected;
        }

        auto& family = it->second;
        if (family.sources.vertex.find("#ifdef MAGE_SKIN") != std::string::npos) {
            auto& handle = family.variants[key | 4u];
            if (!m_Shaders.contains(handle))
                handle = buildShader(family.sources, (key & 1u) != 0, (key & 2u) != 0, true);
            if (!handle.valid()) return std::nullopt;
            resource.skinnedShader = handle;
        }

        const MaterialData packed = packMaterial(desc.params);
        if (!resource.parameters.allocate(sizeof(packed), UniformUsage::Static, &packed))
            return std::nullopt;
        return std::optional<Material>{ std::move(resource) };
    }

    ModelHandle ResourceManager::createModel(const ModelData& data, ShaderHandle shader) {
        if (!m_Initialized || m_FrameActive) {
            Log::error("Cannot create resources while a frame is active or the renderer is uninitialized");
            return {};
        }

        if (!isAlive(shader)) {
            Log::error("Cannot create model with an invalid shader");
            return {};
        }

        std::vector<MaterialDesc> materialDescs;
        materialDescs.reserve(data.materials.size());

        for (std::size_t i = 0; i < data.materials.size(); ++i) {
            const auto desc = makeModelMaterialDesc(data.materials[i], shader);

            if (!desc.has_value()) {
                Log::error("Invalid material ", i, " in model");
                return {};
            }

            materialDescs.push_back(*desc);
        }

        const auto defaultMaterialDesc = makeModelMaterialDesc(ModelMaterial{}, shader);

        if (!defaultMaterialDesc.has_value()) {
            Log::error("Invalid default model material");
            return {};
        }

        if (!validSkins(data) || !validateModelNodes(data.nodes, data.meshes.size())) {
            Log::error("Invalid model hierarchy or transform");
            return {};
        }

        for (std::size_t meshIndex = 0; meshIndex < data.meshes.size(); ++meshIndex) {
            for (const auto& primitive : data.meshes[meshIndex].primitives) {
                if (primitive.material.has_value() &&
                    *primitive.material >= data.materials.size()) {
                    Log::error("Model mesh ", meshIndex, " references an invalid material");
                    return {};
                }
            }
        }

        ModelResource model;

        model.ownedMaterials.reserve(data.materials.size() + 1);
        model.nodes.reserve(data.nodes.size());
        model.meshes.resize(data.meshes.size());

        std::size_t primitiveCapacity = 0;

        for (const auto& mesh : data.meshes) {
            primitiveCapacity += mesh.primitives.size();
        }

        model.ownedMeshes.reserve(primitiveCapacity);

        auto cleanup = makeScopeExit([this, &model]() noexcept {
            for (const auto mesh : model.ownedMeshes) {
                m_Meshes.remove(mesh);
            }

            for (const auto material : model.ownedMaterials) {
                m_Materials.remove(material);
            }
            for (const auto texture : model.ownedTextures) {
                m_Textures.remove(texture);
            }
            });

        // Sampling state belongs to the GL texture. Never alias different
        // encodings or sampler settings, even for the same source image.
        using Key = std::tuple<std::size_t, TextureEncoding, ModelWrap, ModelWrap, ModelFilter, ModelFilter, int>;
        std::map<Key, TextureHandle> uploads;
        auto resolve = [&](const ModelTextureRef& ref, std::size_t slot, int threshold) -> TextureHandle {
            if (ref.texture >= data.textures.size() || ref.encoding != textureSlotEncodings[slot] ||
                ref.texCoord != 0) {
                Log::error("Invalid model texture reference or unsupported UV set at slot ", slot);
                return {};
            }
            const auto& texture = data.textures[ref.texture];
            if (texture.image >= data.images.size()) {
                Log::error("Missing model image at slot ", slot);
                return {};
            }
            const auto& sampler = texture.sampler;
            const Key key{ texture.image, ref.encoding, sampler.wrapS, sampler.wrapT,
                sampler.minFilter, sampler.magFilter, threshold };
            auto entry = uploads.try_emplace(key);
            if (entry.second) {
                GpuTexture gpu(data.images[texture.image], ref.encoding, sampler, threshold);
                if (!gpu.isValid()) {
                    return {};
                }
                // Allocate ownership storage before transferring into the pool.
                model.ownedTextures.emplace_back();
                if (m_Anisotropy > 1.0f) gpu.setAnisotropy(m_Anisotropy);
                const auto handle = m_Textures.add(std::move(gpu));
                model.ownedTextures.back() = handle;
                entry.first->second = handle;
            }
            return entry.first->second;
            };

        std::vector<MaterialHandle> materialHandles(data.materials.size());

        for (std::size_t i = 0; i < data.materials.size(); ++i) {
            const auto& source = data.materials[i];
            const std::array<const std::optional<ModelTextureRef>*, slotIndex(TextureSlot::Count)> refs{
                &source.baseColorTexture, &source.normalTexture, &source.metallicRoughnessTexture,
                &source.occlusionTexture, &source.emissiveTexture
            };
            for (std::size_t slot = 0; slot < refs.size(); ++slot) {
                if (*refs[slot]) {
                    auto& target = materialDescs[i].textures[slot];
                    const int threshold = slot == slotIndex(TextureSlot::BaseColor) &&
                        source.alphaMode == ModelAlphaMode::Mask
                        ? maskThreshold(source.baseColorFactor.a, source.alphaCutoff) : 0;
                    target = resolve(**refs[slot], slot, threshold);
                    if (!target.valid()) {
                        Log::error("Failed to upload material ", i, " texture slot ", slot);
                        return {};
                    }
                }
            }

            const auto handle = createMaterial(materialDescs[i]);

            if (!handle.valid()) {
                Log::error("Failed to create model material ", i);
                return {};
            }

            materialHandles[i] = handle;
            model.ownedMaterials.push_back(handle);
        }

        const auto defaultMaterial = createMaterial(*defaultMaterialDesc);

        if (!defaultMaterial.valid()) {
            Log::error("Failed to create default model material");
            return {};
        }

        model.ownedMaterials.push_back(defaultMaterial);

        for (std::size_t meshIndex = 0; meshIndex < data.meshes.size(); ++meshIndex) {
            const auto& sourceMesh = data.meshes[meshIndex];
            auto& targetMesh = model.meshes[meshIndex];

            targetMesh.primitives.reserve(sourceMesh.primitives.size());

            for (const auto& sourcePrimitive : sourceMesh.primitives) {
                const MaterialHandle material = sourcePrimitive.material.has_value()
                    ? materialHandles[*sourcePrimitive.material]
                    : defaultMaterial;

                const auto* prepared = m_Materials.get(material);
                if (!sourcePrimitive.mesh.skin.empty() &&
                    (!prepared || !m_Shaders.contains(prepared->skinnedShader))) {
                    Log::error("Skinned model requires a skin-capable shader");
                    return {};
                }

                const auto mesh = createMesh(sourcePrimitive.mesh);

                if (!mesh.valid()) {
                    Log::error("Failed to create GPU mesh for model mesh ", meshIndex);
                    return {};
                }

                model.ownedMeshes.push_back(mesh);
                targetMesh.primitives.push_back(ModelPrimitiveResource{ mesh, material });
            }
        }

        model.nodes = data.nodes;
        model.skins = data.skins;

        const ModelHandle handle = m_Models.add(std::move(model));
        cleanup.dismiss();
        return handle;
    }

    bool ResourceManager::createDefaultTextures() {
        TextureData data;

        data.width = 1;
        data.height = 1;

        data.pixels = { 255, 255, 255, 255 };
        data.encoding = TextureEncoding::SRGB;

        const auto whiteColor = createTexture(data);

        if (!whiteColor.valid()) {
            return false;
        }

        data.encoding = TextureEncoding::Linear;

        const auto whiteData = createTexture(data);

        if (!whiteData.valid()) {
            return false;
        }

        data.pixels = { 128, 128, 255, 255 };

        const auto flatNormal = createTexture(data);

        if (!flatNormal.valid()) {
            return false;
        }

        m_DefaultTextures = { whiteColor, flatNormal, whiteData, whiteData, whiteColor };

        return true;
    }

    bool ResourceManager::materialResourcesAlive(const MaterialDesc& desc) const noexcept {
        if (!m_Shaders.contains(desc.shader)) {
            return false;
        }

        for (const auto texture : desc.textures) {
            if (!m_Textures.contains(texture)) {
                return false;
            }
        }

        return true;
    }

    bool ResourceManager::isAlive(MaterialHandle handle) const noexcept {
        return m_Materials.contains(handle);
    }

    bool ResourceManager::isMaterialReady(MaterialHandle handle) const noexcept {
        const auto* material = m_Materials.get(handle);

        if (!material) {
            return false;
        }

        return materialResourcesAlive(material->desc);
    }

}