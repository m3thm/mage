#pragma once

#include <mage/core/ModelData.h>
#include <filesystem>

struct cgltf_image;
struct cgltf_sampler;

namespace mage::GltfLoader::detail {

    void checkTextureFields(const char* json, std::size_t size);
    ModelSampler readSampler(const cgltf_sampler* sampler);
    ModelImage readImage(const cgltf_image& image, const std::filesystem::path& model,
        std::size_t remainingBytes);

}
