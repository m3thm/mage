#pragma once

namespace mage::gfx {

    /*
    This defines a name for a function pointer type.
    A function matching this type accepts a const char* and returns a void*.
    Our Window::getProcAddress() method matches that signature.
    */
    using ProcLoader = void* (*)(const char*);

    bool initializeOpenGL(ProcLoader loader);

}