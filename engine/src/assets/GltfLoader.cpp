#include <mage/assets/GltfLoader.h>
#include <mage/core/Skinning.h>
#include "GltfImage.h"
#include "GltfTangents.h"

#include <mage/core/Log.h>

#include <cgltf.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace mage::GltfLoader {
namespace {

    const char* safeName(const char* name) {
        return name != nullptr && name[0] != '\0' ? name : "(unnamed)";
    }

    const char* describeResult(cgltf_result result) {
        switch (result) {
        case cgltf_result_success:
            return "no error";
        case cgltf_result_data_too_short:
            return "data too short or inconsistent";
        case cgltf_result_unknown_format:
            return "unknown or unsupported file format";
        case cgltf_result_invalid_json:
            return "invalid JSON";
        case cgltf_result_invalid_gltf:
            return "invalid glTF data";
        case cgltf_result_invalid_options:
            return "invalid parser options";
        case cgltf_result_file_not_found:
            return "file not found";
        case cgltf_result_io_error:
            return "I/O error";
        case cgltf_result_out_of_memory:
            return "out of memory";
        case cgltf_result_legacy_gltf:
            return "glTF 1.0 is not supported";
        case cgltf_result_max_enum:
            break;
        }

        return "unknown cgltf error";
    }

    [[noreturn]] void throwError(const std::string& pathText, const std::string& message) {
        throw std::runtime_error("glTF: " + pathText + ": " + message);
    }

    bool allFinite(const float* values, std::size_t count) {
        for (std::size_t i = 0; i < count; ++i) {
            if (!std::isfinite(values[i])) {
                return false;
            }
        }

        return true;
    }

    bool finiteMatrix(const glm::mat4& matrix) {
        for (int column = 0; column < 4; ++column) {
            for (int row = 0; row < 4; ++row) {
                if (!std::isfinite(matrix[column][row])) {
                    return false;
                }
            }
        }

        return true;
    }

    // cgltf writes matrices in column-major order, the same layout glm uses.
    glm::mat4 fromColumnMajor(const float* values) {
        glm::mat4 matrix{ 1.0f };

        for (int column = 0; column < 4; ++column) {
            for (int row = 0; row < 4; ++row) {
                matrix[column][row] = values[column * 4 + row];
            }
        }

        return matrix;
    }

    bool normalizeVector(const float* values, glm::vec3& result) {
        const glm::vec3 vector{ values[0], values[1], values[2] };
        const float lengthSquared = glm::dot(vector, vector);

        if (!std::isfinite(lengthSquared) || !(lengthSquared > 0.0f)) {
            return false;
        }

        result = vector / std::sqrt(lengthSquared);

        return std::isfinite(result.x) && std::isfinite(result.y) && std::isfinite(result.z);
    }

    const char* primitiveTypeName(cgltf_primitive_type type) {
        switch (type) {
        case cgltf_primitive_type_points:
            return "POINTS";
        case cgltf_primitive_type_lines:
            return "LINES";
        case cgltf_primitive_type_line_loop:
            return "LINE_LOOP";
        case cgltf_primitive_type_line_strip:
            return "LINE_STRIP";
        case cgltf_primitive_type_triangles:
            return "TRIANGLES";
        case cgltf_primitive_type_triangle_strip:
            return "TRIANGLE_STRIP";
        case cgltf_primitive_type_triangle_fan:
            return "TRIANGLE_FAN";
        case cgltf_primitive_type_invalid:
        case cgltf_primitive_type_max_enum:
            break;
        }

        return "UNKNOWN";
    }

    // These features are rejected before buffers are loaded so the error names
    // the unsupported feature instead of a generic decode failure.
    void checkFileFeatures(const cgltf_data& data, const std::string& pathText) {
        if (data.extensions_required_count != 0) {
            std::string names;

            for (cgltf_size i = 0; i < data.extensions_required_count; ++i) {
                if (!names.empty()) {
                    names += ", ";
                }
                names += safeName(data.extensions_required[i]);
            }

            throwError(pathText, "required extension(s) not supported: " + names);
        }

        for (cgltf_size i = 0; i < data.skins_count; ++i)
            if (!data.skins[i].joints_count || data.skins[i].joints_count > MaxJoints)
                throwError(pathText, "invalid skin size");

        for (cgltf_size i = 0; i < data.buffer_views_count; ++i) {
            if (data.buffer_views[i].has_meshopt_compression) {
                throwError(pathText, "EXT_meshopt_compression is not supported");
            }
        }
    }

    class Loader {
    public:
        Loader(std::string pathText, const cgltf_data* data)
            : m_PathText(std::move(pathText)), m_Data(data) {
        }

        ModelData run() {
            warnFileFeatures();

            const cgltf_scene* scene = m_Data->scene;

            if (scene == nullptr) {
                if (m_Data->scenes_count == 0) {
                    fail("no scene to load");
                }

                scene = &m_Data->scenes[0];
            }

            std::unordered_map<const cgltf_node*, std::uint8_t> states;

            for (cgltf_size i = 0; i < scene->nodes_count; ++i) {
                if (scene->nodes[i] == nullptr) {
                    fail("scene contains a null root node");
                }

                traverseNode(*scene->nodes[i], glm::mat4{ 1.0f }, std::nullopt, states);
            }

            for (const auto* s : pending) {
                ModelSkin skin;
                for (cgltf_size j = 0; j < s->joints_count; ++j) {
                    auto it = nodeIds.find(s->joints[j]);
                    if (it == nodeIds.end()) fail("joint outside selected scene");
                    skin.joints.push_back(it->second);
                }
                skin.inverseBind.assign(s->joints_count, glm::mat4(1));
                if (const auto* acc = s->inverse_bind_matrices) {
                    if (acc->type != cgltf_type_mat4 || acc->component_type != cgltf_component_type_r_32f ||
                        acc->count < s->joints_count || acc->normalized) fail("invalid inverse binds");
                    auto values = unpackFloats(*acc, 16, "skin", "inverseBindMatrices");
                    for (std::size_t j = 0; j < skin.joints.size(); ++j)
                        skin.inverseBind[j] = fromColumnMajor(values.data() + 16 * j);
                }
                m_Model.skins.push_back(std::move(skin));
            }
            if (!validSkins(m_Model)) fail("invalid skinning data or joint index");
            return std::move(m_Model);
        }

    private:
        std::unordered_map<const cgltf_node*, std::size_t> nodeIds;
        std::vector<const cgltf_skin*> pending;

        [[noreturn]] void fail(const std::string& message) const {
            throwError(m_PathText, message);
        }

        void warn(const std::string& message) const {
            Log::warn("glTF: ", m_PathText, ": ", message);
        }

        std::string nodeContext(const cgltf_node& node) const {
            const auto index = static_cast<std::size_t>(&node - m_Data->nodes);
            std::string context = "node " + std::to_string(index);

            if (node.name != nullptr && node.name[0] != '\0') {
                context += std::string(" ('") + node.name + "')";
            }

            return context;
        }

        std::string meshContext(const cgltf_mesh& mesh) const {
            const auto index = static_cast<std::size_t>(&mesh - m_Data->meshes);
            std::string context = "mesh " + std::to_string(index);

            if (mesh.name != nullptr && mesh.name[0] != '\0') {
                context += std::string(" ('") + mesh.name + "')";
            }

            return context;
        }

        std::string materialContext(const cgltf_material& material) const {
            const auto index = static_cast<std::size_t>(&material - m_Data->materials);
            std::string context = "material " + std::to_string(index);

            if (material.name != nullptr && material.name[0] != '\0') {
                context += std::string(" ('") + material.name + "')";
            }

            return context;
        }

        void warnUnappliedExtensions(const std::string& owner, const cgltf_extension* extensions, cgltf_size count) const {
            for (cgltf_size i = 0; i < count; ++i) {
                warn(owner + ": extension '" + safeName(extensions[i].name) + "' is ignored");
            }
        }

        void warnFileFeatures() const {
            warnUnappliedExtensions("file", m_Data->data_extensions, m_Data->data_extensions_count);

            for (cgltf_size i = 0; i < m_Data->extensions_used_count; ++i) {
                warn(std::string("extension '") + safeName(m_Data->extensions_used[i]) +
                    "' is used but not applied");
            }

            if (m_Data->animations_count != 0) {
                warn("animations are ignored; loading the static node pose (" +
                    std::to_string(m_Data->animations_count) + " animation(s))");
            }

            if (m_Data->cameras_count != 0) {
                warn("cameras are ignored (" + std::to_string(m_Data->cameras_count) + " camera(s))");
            }

            if (m_Data->variants_count != 0) {
                warn("material variants are ignored (" + std::to_string(m_Data->variants_count) +
                    " variant(s))");
            }
        }

        void traverseNode(const cgltf_node& node, const glm::mat4& parentWorld,
            std::optional<std::size_t> parent,
            std::unordered_map<const cgltf_node*, std::uint8_t>& states) {
            const auto inserted = states.emplace(&node, std::uint8_t{ 1 });

            if (!inserted.second) {
                if (inserted.first->second == 1) {
                    fail(nodeContext(node) + ": cycle in node hierarchy");
                }

                fail(nodeContext(node) + ": node is referenced more than once in the scene hierarchy");
            }

            if (node.has_mesh_gpu_instancing) {
                fail(nodeContext(node) + ": EXT_mesh_gpu_instancing is not supported");
            }

            if (node.weights_count != 0) {
                fail(nodeContext(node) + ": morph target weights are not supported");
            }

            if (node.camera != nullptr) {
                warn(nodeContext(node) + ": camera is ignored");
            }

            if (node.light != nullptr) {
                warn(nodeContext(node) + ": light is ignored");
            }

            warnUnappliedExtensions(nodeContext(node), node.extensions, node.extensions_count);

            std::array<float, 16> localValues{};
            cgltf_node_transform_local(&node, localValues.data());

            if (!allFinite(localValues.data(), localValues.size())) {
                fail(nodeContext(node) + ": node transform contains a non-finite value");
            }

            const glm::mat4 local = fromColumnMajor(localValues.data());
            const glm::mat4 world = parentWorld * local;

            if (!finiteMatrix(world)) {
                fail(nodeContext(node) + ": accumulated node transform is non-finite");
            }

            const std::size_t index = m_Model.nodes.size();
            std::optional<std::size_t> mesh;
            if (node.mesh) mesh = resolveMesh(*node.mesh);
            m_Model.nodes.push_back(ModelNode{ node.name ? node.name : "", parent, local, world, mesh });

            nodeIds.emplace(&node, index);
            auto& target = m_Model.nodes.back();
            if (node.has_translation) target.translation = glm::vec3(node.translation[0],
                node.translation[1], node.translation[2]);
            if (node.has_rotation) target.rotation = glm::vec4(node.rotation[0],
                node.rotation[1], node.rotation[2], node.rotation[3]);
            if (node.has_scale) target.scale = glm::vec3(node.scale[0], node.scale[1], node.scale[2]);
            if (node.skin) {
                std::size_t id = 0;
                while (id < pending.size() && pending[id] != node.skin) ++id;
                if (id == pending.size()) pending.push_back(node.skin);
                target.skin = id;
            }

            for (cgltf_size i = 0; i < node.children_count; ++i) {
                if (node.children[i] == nullptr) {
                    fail(nodeContext(node) + ": child node is null");
                }

                traverseNode(*node.children[i], world, index, states);
            }

            // Recursive insertion can rehash states and invalidate the iterator.
            states.at(&node) = 2;
        }

        std::size_t resolveMesh(const cgltf_mesh& mesh) {
            const auto found = m_MeshIndices.find(&mesh);

            if (found != m_MeshIndices.end()) {
                return found->second;
            }

            const std::size_t index = m_Model.meshes.size();
            m_Model.meshes.push_back(parseMesh(mesh));
            m_MeshIndices.emplace(&mesh, index);

            return index;
        }

        std::size_t resolveMaterial(const cgltf_material& material) {
            const auto found = m_MaterialIndices.find(&material);

            if (found != m_MaterialIndices.end()) {
                return found->second;
            }

            const std::size_t index = m_Model.materials.size();
            m_Model.materials.push_back(parseMaterial(material));
            m_MaterialIndices.emplace(&material, index);

            return index;
        }

        ModelMesh parseMesh(const cgltf_mesh& mesh) {
            const std::string context = meshContext(mesh);

            if (mesh.primitives_count == 0) {
                fail(context + ": mesh has no primitives");
            }

            if (mesh.weights_count != 0 || mesh.target_names_count != 0) {
                fail(context + ": morph target weights are not supported");
            }

            warnUnappliedExtensions(context, mesh.extensions, mesh.extensions_count);

            ModelMesh result;
            result.primitives.reserve(static_cast<std::size_t>(mesh.primitives_count));

            for (cgltf_size i = 0; i < mesh.primitives_count; ++i) {
                result.primitives.push_back(parsePrimitive(mesh, mesh.primitives[i], static_cast<std::size_t>(i)));
            }

            return result;
        }

        std::vector<float> unpackFloats(const cgltf_accessor& accessor, std::size_t components, const std::string& context, const char* label) const {
            const std::size_t count = static_cast<std::size_t>(accessor.count);

            if (count > std::numeric_limits<std::size_t>::max() / components) {
                fail(context + ": " + label + " accessor is too large");
            }

            std::vector<float> values(count * components);
            const cgltf_size unpacked = cgltf_accessor_unpack_floats(
                &accessor,
                values.data(),
                static_cast<cgltf_size>(values.size())
            );

            if (unpacked != static_cast<cgltf_size>(values.size())) {
                fail(context + ": failed to unpack " + label + " accessor");
            }

            for (const float value : values) {
                if (!std::isfinite(value)) {
                    fail(context + ": " + label + " contains a non-finite value");
                }
            }

            return values;
        }

        ModelPrimitive parsePrimitive(const cgltf_mesh& mesh, const cgltf_primitive& primitive, std::size_t primitiveIndex) {
            const std::string context = meshContext(mesh) + " primitive " + std::to_string(primitiveIndex);

            if (primitive.type != cgltf_primitive_type_triangles) {
                fail(context + ": primitive mode " + primitiveTypeName(primitive.type) +
                    " is not supported; only TRIANGLES");
            }

            if (primitive.has_draco_mesh_compression) {
                fail(context + ": KHR_draco_mesh_compression is not supported");
            }

            if (primitive.targets_count != 0) {
                fail(context + ": morph targets are not supported");
            }

            if (primitive.mappings_count != 0) {
                warn(context + ": material variants are ignored");
            }

            warnUnappliedExtensions(context, primitive.extensions, primitive.extensions_count);

            bool seenPosition = false;
            bool seenNormal = false;
            bool seenTangent = false;
            bool seenTexcoord0 = false;

            const cgltf_accessor* joints = nullptr, * weights = nullptr;

            for (cgltf_size i = 0; i < primitive.attributes_count; ++i) {
                const cgltf_attribute& attribute = primitive.attributes[i];

                if (attribute.type == cgltf_attribute_type_joints ||
                    attribute.type == cgltf_attribute_type_weights) {
                    auto& dst = attribute.type == cgltf_attribute_type_joints ? joints : weights;
                    if (attribute.index != 0 || dst || !attribute.data)
                        fail(context + ": extra or duplicate skin attributes");
                    dst = attribute.data;
                    continue;
                }

                bool* seen = nullptr;

                if (attribute.type == cgltf_attribute_type_position && attribute.index == 0) {
                    seen = &seenPosition;
                } else if (attribute.type == cgltf_attribute_type_normal && attribute.index == 0) {
                    seen = &seenNormal;
                } else if (attribute.type == cgltf_attribute_type_tangent && attribute.index == 0) {
                    seen = &seenTangent;
                } else if (attribute.type == cgltf_attribute_type_texcoord && attribute.index == 0) {
                    seen = &seenTexcoord0;
                }

                if (seen == nullptr) {
                    warn(context + ": attribute '" + safeName(attribute.name) + "' is ignored");
                } else if (*seen) {
                    fail(context + ": duplicate attribute '" + safeName(attribute.name) + "'");
                } else {
                    *seen = true;
                }
            }

            const cgltf_accessor* position = cgltf_find_accessor(
                &primitive,
                cgltf_attribute_type_position,
                0
            );

            if (position == nullptr) {
                fail(context + ": missing required POSITION attribute");
            }

            const cgltf_accessor* normal = cgltf_find_accessor(&primitive, cgltf_attribute_type_normal, 0);

            const cgltf_accessor* uv = cgltf_find_accessor(&primitive, cgltf_attribute_type_texcoord, 0);

            const cgltf_accessor* tangent = cgltf_find_accessor(&primitive, cgltf_attribute_type_tangent, 0);

            if (position->type != cgltf_type_vec3 ||
                position->component_type != cgltf_component_type_r_32f ||
                position->normalized) {
                fail(context + ": POSITION must be a non-normalized FLOAT VEC3 accessor");
            }

            if (normal && (normal->type != cgltf_type_vec3 ||
                normal->component_type != cgltf_component_type_r_32f ||
                normal->normalized)) {
                fail(context + ": NORMAL must be a non-normalized FLOAT VEC3 accessor");
            }

            if (tangent != nullptr &&
                (tangent->type != cgltf_type_vec4 ||
                    tangent->component_type != cgltf_component_type_r_32f ||
                    tangent->normalized)) {
                fail(context + ": TANGENT must be a non-normalized FLOAT VEC4 accessor");
            }

            if (uv != nullptr) {
                const bool isFloat = uv->component_type == cgltf_component_type_r_32f && !uv->normalized;
                const bool isNormalizedByteOrShort =
                    (uv->component_type == cgltf_component_type_r_8u ||
                        uv->component_type == cgltf_component_type_r_16u) &&
                    uv->normalized;

                if (uv->type != cgltf_type_vec2 || (!isFloat && !isNormalizedByteOrShort)) {
                    fail(context + ": TEXCOORD_0 must be FLOAT VEC2 or normalized "
                        "UNSIGNED_BYTE/UNSIGNED_SHORT VEC2");
                }
            }

            const cgltf_size vertexCount = position->count;

            if (vertexCount == 0) {
                fail(context + ": POSITION accessor is empty");
            }

            if (vertexCount > std::numeric_limits<std::uint32_t>::max()) {
                fail(context + ": vertex count exceeds 32-bit index limits");
            }

            if (normal && normal->count != vertexCount) {
                fail(context + ": NORMAL count does not match POSITION count");
            }

            if (uv != nullptr && uv->count != vertexCount) {
                fail(context + ": TEXCOORD_0 count does not match POSITION count");
            }

            if (tangent != nullptr && tangent->count != vertexCount) {
                fail(context + ": TANGENT count does not match POSITION count");
            }

            const std::size_t vertexCountSize = static_cast<std::size_t>(vertexCount);
            MeshData meshData;
            meshData.vertices.resize(vertexCountSize);

            if (joints || weights) {
                auto integer = [](const cgltf_accessor* v) {
                    return v->component_type == cgltf_component_type_r_8u ||
                        v->component_type == cgltf_component_type_r_16u;
                    };
                if (!joints || !weights || joints->count != vertexCountSize ||
                    weights->count != vertexCountSize || joints->type != cgltf_type_vec4 ||
                    weights->type != cgltf_type_vec4 || joints->normalized || !integer(joints) ||
                    !(integer(weights) ? weights->normalized :
                        weights->component_type == cgltf_component_type_r_32f && !weights->normalized))
                    fail(context + ": invalid joint/weight accessor");
                auto ids = unpackFloats(*joints, 4, context, "JOINTS_0");
                auto ws = unpackFloats(*weights, 4, context, "WEIGHTS_0");
                meshData.skin.resize(vertexCountSize);
                for (std::size_t i = 0; i < vertexCountSize; ++i) {
                    auto& v = meshData.skin[i];
                    float sum = 0;
                    for (int k = 0; k < 4; ++k) {
                        float w = ws[4 * i + k];
                        if (!std::isfinite(w) || w < 0 || w>1 || ids[4 * i + k] >= MaxJoints)
                            fail(context + ": invalid skin influence");
                        v.joints[k] = static_cast<std::uint16_t>(ids[4 * i + k]);
                        v.weights[k] = w;
                        sum += w;
                    }
                    if (!(sum > 0)) fail(context + ": zero skin weights");
                    for (float& w : v.weights) w /= sum;
                }
            }

            const std::vector<float> positions = unpackFloats(*position, 3, context, "POSITION");

            for (std::size_t i = 0; i < vertexCountSize; ++i) {
                const std::size_t offset = i * 3;
                meshData.vertices[i].position = glm::vec3{
                    positions[offset],
                    positions[offset + 1],
                    positions[offset + 2]
                };
            }

            if (normal) {
                const std::vector<float> normals = unpackFloats(*normal, 3, context, "NORMAL");

                for (std::size_t i = 0; i < vertexCountSize; ++i) {
                    glm::vec3 normalized;

                    if (!normalizeVector(normals.data() + i * 3, normalized)) {
                        fail(context + ": NORMAL contains a zero-length vector at vertex " + std::to_string(i));
                    }

                    meshData.vertices[i].normal = normalized;
                }
            }

            if (uv != nullptr) {
                const std::vector<float> uvs = unpackFloats(*uv, 2, context, "TEXCOORD_0");

                for (std::size_t i = 0; i < vertexCountSize; ++i) {
                    const std::size_t offset = i * 2;
                    meshData.vertices[i].uv = glm::vec2{ uvs[offset], uvs[offset + 1] };
                }
            }

            if (normal && tangent) {
                const std::vector<float> tangents = unpackFloats(*tangent, 4, context, "TANGENT");

                for (std::size_t i = 0; i < vertexCountSize; ++i) {
                    const std::size_t offset = i * 4;
                    glm::vec3 direction;

                    if (!normalizeVector(tangents.data() + offset, direction)) {
                        fail(context + ": TANGENT contains a zero-length direction at vertex " +
                            std::to_string(i));
                    }

                    if (std::abs(tangents[offset + 3]) != 1.0f ||
                        std::abs(glm::dot(direction, meshData.vertices[i].normal)) > 0.99999f) {
                        fail(context + ": invalid TANGENT sign or direction at vertex " + std::to_string(i));
                    }
                    meshData.vertices[i].tangent = glm::vec4{
                        direction,
                        tangents[offset + 3]
                    };
                }
            }

            if (primitive.indices != nullptr) {
                const cgltf_accessor& indices = *primitive.indices;

                if (indices.type != cgltf_type_scalar) {
                    fail(context + ": index accessor must be SCALAR");
                }

                if (indices.component_type != cgltf_component_type_r_8u &&
                    indices.component_type != cgltf_component_type_r_16u &&
                    indices.component_type != cgltf_component_type_r_32u) {
                    fail(context + ": index accessor must use UNSIGNED_BYTE, UNSIGNED_SHORT or UNSIGNED_INT");
                }

                if (indices.normalized) {
                    fail(context + ": index accessor must not be normalized");
                }

                if (indices.is_sparse) {
                    fail(context + ": sparse index accessors are not supported");
                }

                if (indices.buffer_view == nullptr) {
                    fail(context + ": index accessor has no buffer view");
                }

                const cgltf_size indexCount = indices.count;

                if (indexCount == 0) {
                    fail(context + ": index accessor is empty");
                }

                if (indexCount % 3 != 0) {
                    fail(context + ": index count is not a multiple of 3");
                }

                if (indexCount > std::numeric_limits<std::uint32_t>::max()) {
                    fail(context + ": index count exceeds 32-bit limits");
                }

                meshData.indices.resize(static_cast<std::size_t>(indexCount));

                const cgltf_size unpacked = cgltf_accessor_unpack_indices(
                    &indices,
                    meshData.indices.data(),
                    sizeof(std::uint32_t),
                    indexCount
                );

                if (unpacked != indexCount) {
                    fail(context + ": failed to unpack indices");
                }

                for (std::size_t i = 0; i < meshData.indices.size(); ++i) {
                    if (meshData.indices[i] >= vertexCount) {
                        fail(context + ": index " + std::to_string(meshData.indices[i]) +
                            " at position " + std::to_string(i) + " is out of range for " +
                            std::to_string(vertexCount) + " vertices");
                    }
                }
            } else {
                if (vertexCount % 3 != 0) {
                    fail(context + ": non-indexed vertex count is not a multiple of 3");
                }

                meshData.indices.resize(vertexCountSize);

                for (std::size_t i = 0; i < vertexCountSize; ++i) {
                    meshData.indices[i] = static_cast<std::uint32_t>(i);
                }
            }

            if (!normal) {
                if (tangent) {
                    warn(context + ": ignoring TANGENT because NORMAL is absent");
                }
                try {
                    detail::generateFlatNormals(meshData);
                } catch (const std::runtime_error& error) {
                    fail(context + ": " + error.what());
                }
            }

            meshData.submeshes.push_back(Submesh{
                0,
                static_cast<std::uint32_t>(meshData.indices.size()),
                0
            });
            meshData.recalculateBounds();

            if (!meshData.bounds.isValid()) {
                fail(context + ": generated mesh bounds are invalid");
            }

            ModelPrimitive result;
            result.mesh = std::move(meshData);

            if (primitive.material != nullptr) {
                result.material = resolveMaterial(*primitive.material);
                const auto& mat = m_Model.materials[*result.material];
                if (mat.normalTexture && mat.normalTexture->texCoord == 0) {
                    if (!uv) {
                        for (auto& vertex : result.mesh.vertices) {
                            vertex.tangent = glm::vec4(0.0f);
                        }
                    } else if ((!normal || !tangent) && !detail::generateTangents(result.mesh)) {
                        warn(context + ": tangent generation failed or degenerate input; using geometric normals");
                    }
                }
                if (!uv && (mat.baseColorTexture || mat.emissiveTexture || mat.normalTexture ||
                    mat.metallicRoughnessTexture || mat.occlusionTexture)) {
                    warn(context + ": textured primitive has no TEXCOORD_0");
                }
            }

            return result;
        }

        void requireFinite(float value, const std::string& context, const char* field) const {
            if (!std::isfinite(value)) {
                fail(context + ": " + field + " is non-finite");
            }
        }

        ModelMaterial parseMaterial(const cgltf_material& material) {
            const std::string context = materialContext(material);
            ModelMaterial result;

            struct ExtensionUse {
                bool used;
                const char* name;
            };

            const ExtensionUse extensionUses[] = {
                { material.has_pbr_specular_glossiness != 0, "KHR_materials_pbrSpecularGlossiness" },
                { material.unlit != 0, "KHR_materials_unlit" },
                { material.has_clearcoat != 0, "KHR_materials_clearcoat" },
                { material.has_transmission != 0, "KHR_materials_transmission" },
                { material.has_volume != 0, "KHR_materials_volume" },
                { material.has_ior != 0, "KHR_materials_ior" },
                { material.has_specular != 0, "KHR_materials_specular" },
                { material.has_sheen != 0, "KHR_materials_sheen" },
                { material.has_emissive_strength != 0, "KHR_materials_emissive_strength" },
                { material.has_iridescence != 0, "KHR_materials_iridescence" },
                { material.has_diffuse_transmission != 0, "KHR_materials_diffuse_transmission" },
                { material.has_anisotropy != 0, "KHR_materials_anisotropy" },
                { material.has_dispersion != 0, "KHR_materials_dispersion" }
            };

            for (const ExtensionUse& extensionUse : extensionUses) {
                if (extensionUse.used) {
                    warn(context + ": extension '" + extensionUse.name +
                        "' is not applied; using core material values");
                }
            }

            warnUnappliedExtensions(context, material.extensions, material.extensions_count);

            const cgltf_pbr_metallic_roughness& pbr = material.pbr_metallic_roughness;

            for (int component = 0; component < 4; ++component) {
                requireFinite(
                    pbr.base_color_factor[component],
                    context,
                    "pbrMetallicRoughness.baseColorFactor"
                );
            }

            result.baseColorFactor = glm::vec4{
                pbr.base_color_factor[0],
                pbr.base_color_factor[1],
                pbr.base_color_factor[2],
                pbr.base_color_factor[3]
            };

            for (int component = 0; component < 3; ++component) {
                requireFinite(material.emissive_factor[component], context, "emissiveFactor");
            }

            result.emissiveFactor = glm::vec3{
                material.emissive_factor[0],
                material.emissive_factor[1],
                material.emissive_factor[2]
            };

            requireFinite(pbr.metallic_factor, context, "pbrMetallicRoughness.metallicFactor");
            requireFinite(pbr.roughness_factor, context, "pbrMetallicRoughness.roughnessFactor");

            result.metallicFactor = pbr.metallic_factor;
            result.roughnessFactor = pbr.roughness_factor;

            // cgltf only initializes normalTexture.scale when normalTexture is
            // present; glTF's default normal scale is 1 when it is absent.
            result.normalScale = material.normal_texture.texture != nullptr
                ? material.normal_texture.scale
                : 1.0f;
            requireFinite(result.normalScale, context, "normalTexture.scale");

            switch (material.alpha_mode) {
            case cgltf_alpha_mode_opaque:
                result.alphaMode = ModelAlphaMode::Opaque;
                break;
            case cgltf_alpha_mode_mask:
                result.alphaMode = ModelAlphaMode::Mask;
                break;
            case cgltf_alpha_mode_blend:
                result.alphaMode = ModelAlphaMode::Blend;
                break;
            case cgltf_alpha_mode_max_enum:
                fail(context + ": unsupported alpha mode");
            }

            if (!std::isfinite(material.alpha_cutoff) || material.alpha_cutoff < 0.0f) {
                fail(context + ": alphaCutoff must be finite and non-negative");
            }

            result.alphaCutoff = material.alpha_cutoff;
            result.doubleSided = material.double_sided != 0;

            const auto bind = [&](const cgltf_texture_view& view, TextureEncoding encoding,
                const char* name) -> std::optional<ModelTextureRef> {
                if (!view.texture) {
                    return std::nullopt;
                }
                const std::string label = context + ": " + name;
                if (view.texcoord < 0) {
                    fail(label + ": negative texCoord");
                }
                if (view.texcoord != 0) {
                    warn(label + ": retaining texCoord index but only TEXCOORD_0 is imported");
                }
                if (view.has_transform) {
                    warn(label + ": KHR_texture_transform ignored, using core UVs");
                }
                return ModelTextureRef{ resolveTexture(*view.texture, label), view.texcoord, encoding };
            };

            result.baseColorTexture = bind(pbr.base_color_texture, TextureEncoding::SRGB, "baseColor");
            result.emissiveTexture = bind(material.emissive_texture, TextureEncoding::SRGB, "emissive");
            result.normalTexture = bind(material.normal_texture, TextureEncoding::Linear, "normal");
            result.metallicRoughnessTexture = bind(pbr.metallic_roughness_texture,
                TextureEncoding::Linear, "metallicRoughness");
            result.occlusionTexture = bind(material.occlusion_texture, TextureEncoding::Linear, "occlusion");
            if (result.occlusionTexture) {
                result.occlusionStrength = material.occlusion_texture.scale;
                if (!std::isfinite(result.occlusionStrength) || result.occlusionStrength < 0.0f ||
                    result.occlusionStrength > 1.0f) {
                    fail(context + ": invalid occlusion strength");
                }
            }

            return result;
        }

        std::size_t resolveTexture(const cgltf_texture& texture, const std::string& label) {
            const auto found = m_TextureIndices.find(&texture);
            if (found != m_TextureIndices.end()) {
                return found->second;
            }
            if (!texture.image) {
                fail(label + ": texture needs a core PNG/JPEG source");
            }
            if (texture.has_basisu || texture.has_webp) {
                warn(label + ": using core image fallback for unsupported compressed texture");
            }
            warnUnappliedExtensions(label, texture.extensions, texture.extensions_count);
            if (texture.sampler) {
                warnUnappliedExtensions(label, texture.sampler->extensions, texture.sampler->extensions_count);
            }

            ModelTexture output;
            try {
                output.sampler = detail::readSampler(texture.sampler);
                const auto entry = m_ImageIndices.emplace(texture.image, m_Model.images.size());
                output.image = entry.first->second;
                if (entry.second) {
                    const auto& source = *texture.image;
                    warnUnappliedExtensions(label, source.extensions, source.extensions_count);
                    auto image = detail::readImage(source, std::filesystem::u8path(m_PathText), m_ImageBudget);
                    m_ImageBudget -= image.pixels.size();
                    m_Model.images.push_back(std::move(image));
                }
            } catch (const std::runtime_error& error) {
                fail(label + ": " + error.what());
            }

            const auto index = m_Model.textures.size();
            m_Model.textures.push_back(output);
            m_TextureIndices.emplace(&texture, index);
            return index;
        }

        // Borrowed parser pointers live only for this load. ModelData owns all output.
        std::unordered_map<const cgltf_texture*, std::size_t> m_TextureIndices;
        std::unordered_map<const cgltf_image*, std::size_t> m_ImageIndices;
        std::size_t m_ImageBudget = 256u * 1024 * 1024;
        std::string m_PathText;
        const cgltf_data* m_Data = nullptr;
        ModelData m_Model;
        std::unordered_map<const cgltf_mesh*, std::size_t> m_MeshIndices;
        std::unordered_map<const cgltf_material*, std::size_t> m_MaterialIndices;
    };

}

ModelData load(const std::filesystem::path& path) {
    const std::string pathText = path.u8string();

    cgltf_options options{};
    cgltf_data* raw = nullptr;

    cgltf_result result = cgltf_parse_file(&options, pathText.c_str(), &raw);

    if (result != cgltf_result_success) {
        throw std::runtime_error("glTF: failed to parse '" + pathText + "': " + describeResult(result));
    }

    const std::unique_ptr<cgltf_data, decltype(&cgltf_free)> data(raw, &cgltf_free);

    // Inspect original tokens before treating null texture pointers as absent.
    try {
        detail::checkTextureFields(data->json, data->json_size);
    } catch (const std::runtime_error& error) {
        throwError(pathText, error.what());
    }

    checkFileFeatures(*data, pathText);

    result = cgltf_load_buffers(&options, data.get(), pathText.c_str());

    if (result != cgltf_result_success) {
        throw std::runtime_error("glTF: failed to load buffers for '" + pathText + "': " +
            describeResult(result));
    }

    result = cgltf_validate(data.get());

    if (result != cgltf_result_success) {
        throw std::runtime_error("glTF: failed to validate '" + pathText + "': " +
            describeResult(result));
    }

    return Loader(pathText, data.get()).run();
}

}
