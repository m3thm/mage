#pragma once

#include <glm/glm.hpp>
#include <cstddef>
#include <type_traits>

namespace mage {

    struct Vertex {
        glm::vec3 position{ 0.0f };
        glm::vec3 normal{ 0.0f };
        glm::vec2 uv{ 0.0f };
        glm::vec4 tangent{ 0.0f };
    };

    /*
    Unlike an ordinary assert(), a static_assert() is evaluated during compilation.
    If the condition is false, the compiler rejects the program.
    These checks remain active even in Release builds.
    */

    static_assert(sizeof(float) == 4, "Vertex requires 32-bit floats");

    static_assert(std::is_standard_layout_v<Vertex>, "Vertex must have a standard memory layout");

    static_assert(std::is_trivially_copyable_v<Vertex>, "Vertex must be trivially copyable");

    static_assert(sizeof(Vertex) == 48, "Unexpected vertex size");

    static_assert(offsetof(Vertex, position) == 0, "Unexpected position offset");

    static_assert(offsetof(Vertex, normal) == 12, "Unexpected normal offset");

    static_assert(offsetof(Vertex, uv) == 24, "Unexpected UV offset");

    static_assert(offsetof(Vertex, tangent) == 32, "Unexpected tangent offset");
}