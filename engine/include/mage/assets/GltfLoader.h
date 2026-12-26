#pragma once

#include <mage/core/ModelData.h>

#include <filesystem>

namespace mage::GltfLoader {

    // Loads a static glTF 2.0 asset (.gltf or .glb).
    // Uses the default scene, or the first scene when no default is specified.
    // Throws std::runtime_error on failure. Ignored non-fatal features are logged
    // through Log::warn.
    ModelData load(const std::filesystem::path& path);

}