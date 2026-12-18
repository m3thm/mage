#pragma once

namespace mage {
    class Application;
}

struct SceneObject {
    mage::Transform transform;

    mage::MeshHandle mesh;
    mage::MaterialHandle material;

    std::uint32_t flags = 0;
};

// This is an application-specific function, not part of the engine's public interface.
int runSandbox(mage::Application& app, bool debugOutputEnabled);