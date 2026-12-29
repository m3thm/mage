#pragma once
#include <mage/core/ModelData.h>
#include <algorithm>

namespace mage {
    using Pose = std::vector<glm::mat4>;
    struct EvaluatedPose {
        Pose world;
        std::vector<Pose> palettes;
    };
    inline bool validJointMatrix(const glm::mat4& m) {
        for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j)
            if (!std::isfinite(m[i][j])) return false;
        return m[0][3] == 0 && m[1][3] == 0 && m[2][3] == 0 && m[3][3] == 1;
    }
    inline std::optional<EvaluatedPose> evaluatePose(
        const std::vector<ModelNode>& nodes, const std::vector<ModelSkin>& skins,
        const Pose* local = nullptr) {
        if (local && local->size() != nodes.size()) return {};
        EvaluatedPose out;
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            const auto& n = nodes[i];
            if ((n.parent && *n.parent >= i) || (n.skin && *n.skin >= skins.size())) return {};
            const auto& m = local ? (*local)[i] : n.local;
            const auto w = n.parent ? out.world[*n.parent] * m : m;
            if (!validJointMatrix(w)) return {};
            out.world.push_back(w);
        }
        for (const auto& s : skins) {
            if (s.joints.empty() || s.joints.size() > MaxJoints ||
                s.joints.size() != s.inverseBind.size()) return {};
            out.palettes.emplace_back();
            for (std::size_t j = 0; j < s.joints.size(); ++j) {
                if (s.joints[j] >= nodes.size()) return {};
                const auto m = out.world[s.joints[j]] * s.inverseBind[j];
                if (!validJointMatrix(m)) return {};
                out.palettes.back().push_back(m);
            }
        }
        return out;
    }

    inline bool validStream(const MeshData& m, std::size_t limit) {
        if (m.skin.empty()) return limit == 0;
        if (!limit || limit > MaxJoints || m.skin.size() != m.vertices.size()) return false;
        for (const auto& v : m.skin) {
            float sum = 0;
            for (int k = 0; k < 4; ++k) {
                if (v.joints[k] >= limit || !(v.weights[k] >= 0)) return false;
                sum += v.weights[k];
            }
            if (!(std::abs(sum - 1.0f) < 1e-5f)) return false;
        }
        return true;
    }
    inline bool validSkins(const ModelData& data) {
        if (!evaluatePose(data.nodes, data.skins)) return false;
        for (const auto& n : data.nodes) {
            if (!n.mesh) { if (n.skin) return false; continue; }
            if (*n.mesh >= data.meshes.size()) return false;
            for (const auto& p : data.meshes[*n.mesh].primitives)
                if (!validStream(p.mesh, n.skin ? data.skins[*n.skin].joints.size() : 0)) return false;
        }
        return true;
    }
    inline std::vector<AABB> jointBounds(const MeshData& m) {
        std::vector<AABB> boxes;
        for (std::size_t i = 0; i < m.skin.size(); ++i) {
            const auto& v = m.skin[i];
            for (int k = 0; k < 4; ++k) {
                const std::size_t j = v.joints[k];
                if (boxes.size() <= j) boxes.resize(j + 1);
                if (v.weights[k] > 0) boxes[j].expand(m.vertices[i].position);
            }
        }
        return boxes;
    }
    inline AABB posedBounds(const std::vector<AABB>& boxes, const Pose& palette) {
        AABB result;
        if (palette.size() < boxes.size()) return result;
        for (std::size_t j = 0; j < boxes.size(); ++j) if (boxes[j].isValid()) {
            auto b = boxes[j].transformed(palette[j]);
            if (!b.isValid()) return {};
            result.expand(b.minimum);
            result.expand(b.maximum);
        }
        return result;
    }
}