#include "GltfTangents.h"

#include <mikktspace.h>

#include <cmath>
#include <limits>
#include <map>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace mage::GltfLoader::detail {
namespace {
    struct Input {
        const MeshData& mesh;
        std::vector<glm::vec4> corners;
    };

    Input& input(const SMikkTSpaceContext* context) {
        return *static_cast<Input*>(context->m_pUserData);
    }

    const Vertex& vertex(const SMikkTSpaceContext* context, int face, int corner) {
        const auto& mesh = input(context).mesh;
        return mesh.vertices[mesh.indices[3 * face + corner]];
    }

    // Callbacks only access preallocated storage. No exceptions cross the C API.
    SMikkTSpaceInterface callbacks() {
        SMikkTSpaceInterface api{};
        api.m_getNumFaces = [](const SMikkTSpaceContext* ctx) {
            return static_cast<int>(input(ctx).mesh.indices.size() / 3);
        };
        api.m_getNumVerticesOfFace = [](const SMikkTSpaceContext*, int) { return 3; };
        api.m_getPosition = [](const SMikkTSpaceContext* ctx, float* out, int f, int i) {
            const auto& p = vertex(ctx, f, i).position;
            out[0] = p.x; out[1] = p.y; out[2] = p.z;
        };
        api.m_getNormal = [](const SMikkTSpaceContext* ctx, float* out, int f, int i) {
            const auto& n = vertex(ctx, f, i).normal;
            out[0] = n.x; out[1] = n.y; out[2] = n.z;
        };
        api.m_getTexCoord = [](const SMikkTSpaceContext* ctx, float* out, int f, int i) {
            const auto& uv = vertex(ctx, f, i).uv;
            out[0] = uv.x; out[1] = uv.y;
        };
        api.m_setTSpaceBasic = [](const SMikkTSpaceContext* ctx, const float* t, float sign, int f, int i) {
            input(ctx).corners[3 * f + i] = glm::vec4(t[0], t[1], t[2], sign);
        };
        return api;
    }

    glm::dvec3 areaVector(const Vertex& a, const Vertex& b, const Vertex& c) {
        const glm::dvec3 origin(a.position);
        return glm::cross(glm::dvec3(b.position) - origin, glm::dvec3(c.position) - origin);
    }
}

    void generateFlatNormals(MeshData& mesh) {
        std::vector<Vertex> flat;
        flat.reserve(mesh.indices.size());
        std::vector<VertexSkin> split;
        for (std::size_t i = 0; i < mesh.indices.size(); i += 3) {
            const auto area = areaVector(mesh.vertices[mesh.indices[i]],
                mesh.vertices[mesh.indices[i + 1]], mesh.vertices[mesh.indices[i + 2]]);
            if (!(glm::dot(area, area) > 0.0)) {
                throw std::runtime_error("cannot generate a flat normal for a zero-area triangle");
            }
            const glm::vec3 normal(glm::normalize(area));
            for (std::size_t j = i; j < i + 3; ++j) {
                flat.push_back(mesh.vertices[mesh.indices[j]]);
                if (!mesh.skin.empty()) split.push_back(mesh.skin[mesh.indices[j]]);
                flat.back().normal = normal;
                mesh.indices[j] = static_cast<std::uint32_t>(j);
            }
        }
        mesh.vertices = std::move(flat);
        mesh.skin = std::move(split);
    }

    bool generateTangents(MeshData& mesh) {
        const auto count = mesh.indices.size();
        if (!count || count % 3 || count > std::numeric_limits<int>::max() / 4) {
            return false;
        }
        // Undefined UV derivatives: use geometric shading for the whole primitive.
        for (std::size_t i = 0; i < count; i += 3) {
            const auto& a = mesh.vertices[mesh.indices[i]];
            const auto& b = mesh.vertices[mesh.indices[i + 1]];
            const auto& c = mesh.vertices[mesh.indices[i + 2]];
            const auto u = b.uv - a.uv;
            const auto v = c.uv - a.uv;
            const float det = u.x * v.y - u.y * v.x;
            const auto area = areaVector(a, b, c);
            if (!std::isfinite(det) || std::abs(det) <= std::numeric_limits<float>::min() ||
                !(glm::dot(area, area) > 0.0)) {
                return false;
            }
        }

        Input source{ mesh, std::vector<glm::vec4>(count, glm::vec4(0.0f)) };
        auto api = callbacks();
        SMikkTSpaceContext context{ &api, &source };
        if (!genTangSpaceDefault(&context)) {
            return false;
        }

        // Re-index by original vertex AND per-corner result. Mirrored islands
        // can share an index while requiring different signs or directions.
        using Key = std::tuple<std::uint32_t, float, float, float, float>;
        std::map<Key, std::uint32_t> lookup;
        std::vector<Vertex> vertices;
        std::vector<VertexSkin> split;
        std::vector<std::uint32_t> indices;
        indices.reserve(count);
        for (std::size_t i = 0; i < count; ++i) {
            const auto index = mesh.indices[i];
            const auto& t = source.corners[i];
            const auto axis = glm::cross(mesh.vertices[index].normal, glm::vec3(t));
            const float length2 = glm::dot(axis, axis);
            if (!std::isfinite(length2) || length2 < 1e-12f || std::abs(t.w) != 1.0f) {
                return false;
            }
            const auto entry = lookup.try_emplace(Key{ index, t.x, t.y, t.z, t.w },
                static_cast<std::uint32_t>(vertices.size()));
            if (entry.second) {
                vertices.push_back(mesh.vertices[index]);
                if (!mesh.skin.empty()) split.push_back(mesh.skin[index]);
                vertices.back().tangent = t;
            }
            indices.push_back(entry.first->second);
        }
        mesh.vertices = std::move(vertices);
        mesh.skin = std::move(split);
        mesh.indices = std::move(indices);
        return true;
    }
}
