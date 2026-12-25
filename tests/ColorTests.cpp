#include <mage/core/Color.h>

#include <cmath>
#include <iostream>

int main() {
    using namespace mage;

    int failures = 0;

    const auto expect = [&failures](bool condition, const char* name) {
        if (!condition) {
            std::cerr << "FAILED: " << name << '\n';
            ++failures;
        }
        };

    const auto near = [](float a, float b, float epsilon = 1.0e-5f) {
        return std::fabs(a - b) <= epsilon;
        };

    expect(near(color::srgbToLinear(0.0f), 0.0f), "Black stays black");
    expect(near(color::srgbToLinear(1.0f), 1.0f), "White stays white");

    expect(near(color::srgbToLinear(0.02f), 0.02f / 12.92f), "Linear segment");
    expect(near(color::srgbToLinear(0.04045f), 0.04045f / 12.92f), "Linear segment boundary");

    expect(near(color::srgbToLinear(0.5f), 0.21404114f), "Mid grey decodes to linear");
    expect(
        near(color::srgbToLinear(0.04045f), color::srgbToLinear(0.04046f)),
        "Transfer function is continuous at the breakpoint"
    );

    const glm::vec4 authored(0.5f, 0.5f, 0.5f, 0.25f);
    const glm::vec4 decoded = color::srgbToLinear(authored);

    expect(
        near(decoded.r, 0.21404114f) &&
        near(decoded.g, 0.21404114f) &&
        near(decoded.b, 0.21404114f),
        "RGB components are decoded"
    );
    expect(near(decoded.a, 0.25f), "Alpha is preserved");

    const glm::vec3 decoded3 = color::srgbToLinear(glm::vec3(0.5f));

    expect(
        near(decoded3.x, decoded.r) &&
        near(decoded3.y, decoded.r) &&
        near(decoded3.z, decoded.r),
        "Vec3 overload matches"
    );

    std::cout << "Failures: " << failures << '\n';

    return failures == 0 ? 0 : 1;
}