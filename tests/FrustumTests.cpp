#include <mage/core/Frustum.h>
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <limits>

namespace {

    mage::AABB makeBox(const glm::vec3& center, float halfSize) {
        const glm::vec3 extent(halfSize);
        mage::AABB bounds;

        bounds.expand(center - extent);
        bounds.expand(center + extent);

        return bounds;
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

    const glm::mat4 identity(1.0f);

    // An identity clip matrix describes the canonical cube from -1 to +1.
    const auto canonical = Frustum::fromViewProjection(identity);

    expect(canonical.has_value(), "Identity extraction");

    if (!canonical) {
        return 1;
    }

    expect(canonical->mayIntersect(makeBox(glm::vec3(0.0f), 0.25f)), "Inside canonical volume");

    expect(!canonical->mayIntersect(makeBox(glm::vec3(2.0f, 0.0f, 0.0f), 0.25f)), "Outside canonical volume");

    expect(canonical->mayIntersect(makeBox(glm::vec3(1.25f, 0.0f, 0.0f), 0.5f)), "Intersecting boundary");

    expect(canonical->mayIntersect(makeBox(glm::vec3(1.5f, 0.0f, 0.0f), 0.5f)), "Touching boundary");

    expect(canonical->mayIntersect(makeBox(glm::vec3(1.000001f, 0.0f, 0.0f), 0.0f)), "Numerical boundary tolerance");

    expect(canonical->mayIntersect(AABB{}), "Invalid bounds are not culled");

    // Camera at the origin, looking along -Z.
    const glm::mat4 projection = glm::perspective(glm::radians(90.0f), 1.0f, 1.0f, 10.0f);
    const auto perspective = Frustum::fromViewProjection(projection);

    expect(perspective.has_value(), "Perspective extraction");

    if (!perspective) {
        return 1;
    }

    expect(perspective->mayIntersect(makeBox(glm::vec3(0.0f, 0.0f, -5.0f), 0.25f)), "Inside perspective frustum");

    expect(!perspective->mayIntersect(makeBox(glm::vec3(-6.0f, 0.0f, -5.0f), 0.25f)), "Outside left plane");

    expect(!perspective->mayIntersect(makeBox(glm::vec3(6.0f, 0.0f, -5.0f), 0.25f)), "Outside right plane");

    expect(!perspective->mayIntersect(makeBox(glm::vec3(0.0f, -6.0f, -5.0f), 0.25f)), "Outside bottom plane");

    expect(!perspective->mayIntersect(makeBox(glm::vec3(0.0f, 6.0f, -5.0f), 0.25f)), "Outside top plane");

    expect(!perspective->mayIntersect(makeBox(glm::vec3(0.0f, 0.0f, -0.5f), 0.1f)), "Before near plane");

    expect(!perspective->mayIntersect(makeBox(glm::vec3(0.0f, 0.0f, -12.0f), 0.25f)), "Beyond far plane");

    expect(!perspective->mayIntersect(makeBox(glm::vec3(0.0f, 0.0f, 2.0f), 0.25f)), "Behind camera");

    expect(perspective->mayIntersect(makeBox(glm::vec3(5.5f, 0.0f, -5.0f), 0.75f)), "Partially visible object");

    expect(perspective->mayIntersect(makeBox(glm::vec3(0.0f, 0.0f, -5.0f), 20.0f)), "Box enclosing frustum");

    // Test real world-space plane extraction using a translated and rotated camera.
    const glm::mat4 view = glm::lookAt(glm::vec3(3.0f, 2.0f, 4.0f), glm::vec3(4.0f, 2.0f, 4.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    const auto moved = Frustum::fromViewProjection(projection * view);

    expect(moved.has_value(), "Translated and rotated frustum");

    if (!moved) {
        return 1;
    }

    expect(moved->mayIntersect(makeBox(glm::vec3(8.0f, 2.0f, 4.0f), 0.25f)), "Visible to moved camera");

    expect(!moved->mayIntersect(makeBox(glm::vec3(0.0f, 2.0f, 4.0f), 0.25f)), "Behind moved camera");

    expect(!Frustum::fromViewProjection(glm::mat4(0.0f)).has_value(), "Degenerate matrix");

    glm::mat4 invalid(1.0f);
    invalid[0][0] = std::numeric_limits<float>::quiet_NaN();

    expect(!Frustum::fromViewProjection(invalid).has_value(), "Non-finite matrix");

    std::cout << "Failures: " << failures << '\n';

    return failures == 0 ? 0 : 1;
}
