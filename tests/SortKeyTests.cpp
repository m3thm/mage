#include <mage/render/DrawCommand.h>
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

    const auto less = [](const auto& a, const auto& b) {
        return a.has_value() && b.has_value() && *a < *b;
    };

    const ShaderHandle shader{ 0, 1 };
    const MaterialHandle material{ 0, 1 };
    const MeshHandle mesh{ 0, 1 };

    const auto nearKey = makeOpaqueSortKey(shader, material, mesh, 1.0f);
    const auto farKey = makeOpaqueSortKey(shader, material, mesh, 100.0f);

    expect(less(nearKey, farKey), "Near depth sorts before far depth");

    expect(less(makeOpaqueSortKey(shader, material, mesh, 100.0f), makeOpaqueSortKey(shader, material, MeshHandle{ 1, 1 }, 1.0f)), "Mesh sorts before depth");

    expect(less(makeOpaqueSortKey(shader, material, MeshHandle{ 65535, 1 }, 100.0f), makeOpaqueSortKey(shader, MaterialHandle{ 1, 1 }, mesh, 1.0f)), "Material sorts before mesh and depth");

    expect(less(makeOpaqueSortKey(shader, MaterialHandle{ 65535, 1 }, MeshHandle{ 65535, 1 }, 100.0f), makeOpaqueSortKey(ShaderHandle{ 1, 1 }, material, mesh, 1.0f)), "Shader sorts before other fields");

    const auto zero = makeOpaqueSortKey(shader, material, mesh, 0.0f);
    const auto negative = makeOpaqueSortKey(shader, material, mesh, -1.0f);

    expect(zero && negative && *zero == *negative, "Negative depth clamps to zero");

    expect(makeOpaqueSortKey(ShaderHandle{ 1023, 1 }, MaterialHandle{ 65535, 1 }, MeshHandle{ 65535, 1 }, 100.0f).has_value(), "Maximum supported resource indices");

    expect(!makeOpaqueSortKey(ShaderHandle{}, material, mesh, 1.0f), "Invalid shader handle");

    expect(!makeOpaqueSortKey(shader, material, mesh, std::numeric_limits<float>::quiet_NaN()), "NaN depth rejected");

    expect(!makeOpaqueSortKey(shader, material, mesh, std::numeric_limits<float>::infinity()), "Infinite depth rejected");

#ifdef NDEBUG

    // Debug builds intentionally assert on field overflow.
    expect(!makeOpaqueSortKey(ShaderHandle{ 1024, 1 }, material, mesh, 1.0f), "Shader field overflow rejected");

    expect(!makeOpaqueSortKey(shader, MaterialHandle{ 65536, 1 }, mesh, 1.0f), "Material field overflow rejected");

    expect(!makeOpaqueSortKey(shader, material, MeshHandle{ 65536, 1 }, 1.0f), "Mesh field overflow rejected");

#endif

    std::cout << "Failures: " << failures << '\n';

    return failures == 0 ? 0 : 1;
}
