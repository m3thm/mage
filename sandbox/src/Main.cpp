#include "Sandbox.h"

#include <mage/core/Application.h>
#include <mage/core/Log.h>
#include <mage/gfx/Context.h>
#include <mage/gfx/DebugOutput.h>
#include <mage/gfx/FrameCommands.h>
#include <exception>

int main() {
    mage::WindowDesc desc;

    desc.width = 800;
    desc.height = 600;
    desc.title = "mage";
    desc.vsync = true;

    mage::Application app(desc);

    if (!app.isValid()) {
        return -1;
    }

    if (!mage::gfx::initializeOpenGL(mage::Window::getProcAddress)) {
        return -1;
    }

    bool debugOutputEnabled = false;

#ifndef NDEBUG
    debugOutputEnabled = mage::gfx::enableDebugOutput();

    if (!debugOutputEnabled) {
        mage::Log::info("Using OpenGL error-checking fallback");
    }
#endif

    mage::gfx::enableDepthTesting();

    app.getInput().setCursorCaptured(true);

    try {
        return runRendererPreview(app, debugOutputEnabled);
    }
    catch (const std::exception& error) {
        mage::Log::error("Sandbox failed: ", error.what());
        return -1;
    }
}