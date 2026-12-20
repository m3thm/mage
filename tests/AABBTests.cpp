#include <mage/core/AABB.h>

#include <glm/gtc/matrix_transform.hpp>

#include <iostream>
#include <limits>

namespace {

    bool near(const glm::vec3& actual, const glm::vec3& expected) {
        constexpr float tolerance = 1e-5f;

        return glm::all(glm::lessThanEqual(glm::abs(actual - expected), glm::vec3(tolerance)));
    }

    bool matches(const mage::AABB& bounds, const glm::vec3& minimum, const glm::vec3& maximum) {
        return bounds.isValid() && near(bounds.minimum, minimum) && near(bounds.maximum, maximum);
    }

}

int main() {
    using namespace mage;

    int failures = 0;

    const auto expect = [&failures](bool condition, const char* name) {
        if (!condition) {
            std::cerr << "FAILED: " << name << '\n';
            ++failures;
        }
        else {
            std::cout << "PASS: " << name << '\n';
        }
        };

    AABB local;

    local.expand(glm::vec3(-1.0f, -2.0f, -3.0f));
    local.expand(glm::vec3(3.0f, 4.0f, 5.0f));

    const glm::mat4 identity(1.0f);

    expect(near(local.center(), glm::vec3(1.0f)), "Local center");

    expect(near(local.halfExtents(), glm::vec3(2.0f, 3.0f, 4.0f)), "Local half-extents");

    expect(matches(local.transformed(identity), local.minimum, local.maximum), "Identity transformation");

    const glm::mat4 translation = glm::translate(identity, glm::vec3(10.0f, -5.0f, 2.0f));

    expect(matches(local.transformed(translation), glm::vec3(9.0f, -7.0f, -1.0f), glm::vec3(13.0f, -1.0f, 7.0f)), "Translation");

    const glm::mat4 rotation = glm::rotate(identity, glm::radians(90.0f), glm::vec3(0.0f, 0.0f, 1.0f));

    expect(matches(local.transformed(rotation), glm::vec3(-4.0f, -1.0f, -3.0f), glm::vec3(2.0f, 3.0f, 5.0f)), "Rotation");

    const glm::mat4 scale = glm::scale(identity, glm::vec3(-2.0f, 3.0f, 0.5f));

    expect(matches(local.transformed(scale), glm::vec3(-6.0f, -6.0f, -1.5f), glm::vec3(2.0f, 12.0f, 2.5f)), "Mirrored non-uniform scale");

    expect(matches(local.transformed(translation * rotation * scale), glm::vec3(-2.0f, -11.0f, 0.5f), glm::vec3(16.0f, -3.0f, 4.5f)), "Combined transformation");

    glm::mat4 shear(1.0f);
    shear[1][0] = 2.0f;

    expect(matches(local.transformed(shear),glm::vec3(-5.0f, -2.0f, -3.0f), glm::vec3(11.0f, 4.0f, 5.0f)), "Shear");

    const glm::mat4 flattened = glm::scale(identity, glm::vec3(1.0f, 1.0f, 0.0f));

    expect(matches(local.transformed(flattened), glm::vec3(-1.0f, -2.0f, 0.0f), glm::vec3(3.0f, 4.0f, 0.0f)), "Zero extent");

    expect(!AABB{}.transformed(identity).isValid(), "Invalid local bounds");

    glm::mat4 nonFinite(1.0f);

    nonFinite[3][0] = std::numeric_limits<float>::quiet_NaN();

    expect(!local.transformed(nonFinite).isValid(), "Non-finite transformation");

    glm::mat4 projective(1.0f);
    projective[0][3] = 0.25f;

    expect(!local.transformed(projective).isValid(), "Non-affine transformation");

    std::cout << "Failures: " << failures << '\n';

    return failures == 0 ? 0 : 1;
}