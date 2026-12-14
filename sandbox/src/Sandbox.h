#pragma once

namespace mage {
    class Application;
}

// This is an application-specific function, not part of the engine's public interface.
int runSandbox(mage::Application& app, bool debugOutputEnabled);