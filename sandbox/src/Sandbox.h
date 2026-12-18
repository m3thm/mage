#pragma once

namespace mage {
    class Application;
}

// This is an application-specific function, not part of the engine's public interface.
int runLegacySandbox(mage::Application& app, bool debugOutputEnabled);
int runRendererPreview(mage::Application& app, bool debugOutputEnabled);