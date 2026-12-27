#include <mage/core/MeshBuilder.h>
#include <cmath>
#include <iostream>

namespace {
    int fail(const char* message) {
        std::cerr << message << '\n';
        return 1;
    }
}

int main() {
    const auto mesh = mage::MeshBuilder::makeSphere();
    if (mesh.vertices.size() != 65u * 33u ||
        mesh.indices.size() != 6u * 64u * 31u ||
        mesh.submeshes.size() != 1u ||
        mesh.submeshes[0].firstIndex != 0u ||
        mesh.submeshes[0].indexCount != mesh.indices.size() ||
        !mesh.bounds.isValid()) {
        return fail("Invalid sphere counts, submesh or bounds");
    }

    for (const auto& vertex : mesh.vertices) {
        const glm::vec3 t(vertex.tangent);
        if (!(std::abs(glm::length(vertex.position) - 1.0f) < 1e-5f &&
            glm::length(vertex.normal - vertex.position) < 1e-5f &&
            std::abs(glm::length(t) - 1.0f) < 1e-5f &&
            std::abs(glm::dot(t, vertex.normal)) < 1e-5f &&
            vertex.tangent.w == 1.0f)) {
            return fail("Invalid radius or tangent frame");
        }
    }

    for (std::size_t y = 0; y <= 32u; ++y) {
        const auto& left = mesh.vertices[y * 65u];
        const auto& right = mesh.vertices[y * 65u + 64u];
        if (glm::length(left.position - right.position) > 1e-6f ||
            left.uv.x != 0.0f || right.uv.x != 1.0f) {
            return fail("Invalid UV seam");
        }
    }

    for (const auto index : mesh.indices) {
        if (index >= mesh.vertices.size()) return fail("Index out of range");
    }
    for (std::size_t i = 0; i < mesh.indices.size(); i += 3) {
        const auto& a = mesh.vertices[mesh.indices[i]].position;
        const auto& b = mesh.vertices[mesh.indices[i + 1]].position;
        const auto& c = mesh.vertices[mesh.indices[i + 2]].position;
        if (!(glm::dot(glm::cross(b - a, c - a), a) > 0.0f)) {
            return fail("Degenerate or inward-facing triangle");
        }
    }
    return 0;
}