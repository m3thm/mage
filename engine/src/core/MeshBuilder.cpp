#include <mage/core/MeshBuilder.h>

#include <cmath>
#include <stdexcept>

namespace mage::MeshBuilder {

    MeshData makeCube(float edgeLength) {
        const float halfExtent = edgeLength * 0.5f;

        if (!std::isfinite(edgeLength) || halfExtent <= 0.0f) {
            throw std::invalid_argument("Cube requires a positive finite edge length");
        }

        MeshData mesh;

        /*
        std::vector::reserve() allocates enough storage for a specified number of elements without constructing those elements.
        Unlike resize(), it does not change the vector's logical size.
        */

        mesh.vertices.reserve(24);
        mesh.indices.reserve(36);

        for (int axis = 0; axis < 3; ++axis) {
            for (int side = -1; side <= 1; side += 2) {
                glm::vec3 normal(0.0f);
                normal[axis] = static_cast<float>(side);

                const glm::vec3 referenceAxis = axis == 1 ? glm::vec3(0.0f, 0.0f, -1.0f) : glm::vec3(0.0f, 1.0f, 0.0f);
                const glm::vec3 tangent = glm::cross(referenceAxis, normal);
                const glm::vec3 bitangent = glm::cross(normal, tangent);
                const glm::vec3 centre = normal * halfExtent;

                const auto firstVertex = static_cast<std::uint32_t>(mesh.vertices.size());

                for (int row = 0; row < 2; ++row) {
                    for (int column = 0; column < 2; ++column) {

                        const float u = static_cast<float>(column);
                        const float v = static_cast<float>(row);

                        const float horizontalOffset = (2.0f * u - 1.0f) * halfExtent;
                        const float verticalOffset = (2.0f * v - 1.0f) * halfExtent;

                        Vertex vertex;
                        vertex.position = centre + tangent * horizontalOffset + bitangent * verticalOffset;

                        vertex.normal = normal;
                        vertex.uv = glm::vec2(u, v);
                        vertex.tangent = glm::vec4(tangent, 1.0f);

                        mesh.vertices.push_back(vertex);
                    }
                }

                mesh.indices.insert(
                    mesh.indices.end(),
                    {
                        firstVertex,
                        firstVertex + 1u,
                        firstVertex + 3u,
                        firstVertex,
                        firstVertex + 3u,
                        firstVertex + 2u
                    }
                );
            }
        }

        mesh.submeshes.push_back({ 0u, static_cast<std::uint32_t>(mesh.indices.size()), 0u });
        mesh.recalculateBounds();

        return mesh;
    }

    MeshData makeQuad(float edgeLength) {
        const float halfExtent = edgeLength * 0.5f;

        if (!std::isfinite(edgeLength) || halfExtent <= 0.0f) {
            throw std::invalid_argument("Quad requires a positive finite edge length");
        }

        MeshData mesh;

        mesh.vertices.reserve(4);
        mesh.indices.reserve(6);

        const glm::vec3 positions[] = {
            { -halfExtent, -halfExtent, 0.0f },
            { halfExtent, -halfExtent, 0.0f },
            { halfExtent,  halfExtent, 0.0f },
            { -halfExtent,  halfExtent, 0.0f }
        };

        const glm::vec2 uvs[] = {
            { 0.0f, 0.0f },
            { 1.0f, 0.0f },
            { 1.0f, 1.0f },
            { 0.0f, 1.0f }
        };

        for (std::size_t i = 0; i < 4; ++i) {
            Vertex vertex;
            vertex.position = positions[i];
            vertex.normal = glm::vec3(0.0f, 0.0f, 1.0f);
            vertex.uv = uvs[i];
            vertex.tangent = glm::vec4(1.0f, 0.0f, 0.0f, 1.0f);

            mesh.vertices.push_back(vertex);
        }

        mesh.indices = {
            0u, 1u, 2u,
            0u, 2u, 3u
        };

        mesh.submeshes.push_back({ 0u, static_cast<std::uint32_t>(mesh.indices.size()), 0u });
        mesh.recalculateBounds();

        return mesh;
    }
}