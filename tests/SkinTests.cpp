#include <mage/core/Skinning.h>
#include <mage/assets/GltfLoader.h>
#include "../engine/src/assets/GltfTangents.h"
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#define CHECK(x) do { if (!(x)) { std::cerr<<"Failure at "<<__LINE__<<std::endl; return 1; } } while(false)
int main(int argc, char** argv) {
    using namespace mage;
    const glm::mat4 I(1);
    std::vector<ModelNode> nodes(3);
    nodes[1].parent = 0;
    nodes[1].local = glm::translate(I, { 1,0,0 });
    nodes[2].parent = 1;
    nodes[2].local = nodes[1].local;
    ModelSkin skin{ { 0,1 },{ I,glm::inverse(nodes[1].local) } };
    auto rest = evaluatePose(nodes, { skin });
    CHECK(rest && rest->palettes[0][1] == I);
    Pose local{ glm::rotate(I,glm::radians(90.f),glm::vec3(0,0,1)),nodes[1].local,nodes[2].local };
    auto bent = evaluatePose(nodes, { skin }, &local);
    CHECK(bent && glm::length(bent->world[2][3] - glm::vec4(0, 2, 0, 1)) < 1e-5f);
    CHECK(glm::length(bent->palettes[0][1] * glm::vec4(1, 0, 0, 1) - glm::vec4(0, 1, 0, 1)) < 1e-5f);
    local.pop_back();
    CHECK(!evaluatePose(nodes, { skin }, &local));
    MeshData m;
    m.indices = { 0,1,2,1,3,2 };
    for (int i = 0; i < 4; ++i) {
        Vertex v;
        v.position = { float(i % 2),float(i / 2),0 };
        v.normal = { 0,0,1 };
        v.uv = i == 3 ? glm::vec2(0) : glm::vec2(v.position);
        m.vertices.push_back(v);
        VertexSkin s{};
        s.joints[0] = static_cast<std::uint16_t>(i);
        s.weights[0] = 0.75f;
        s.weights[1] = 0.25f;
        m.skin.push_back(s);
    }
    auto flat = m;
    GltfLoader::detail::generateFlatNormals(flat);
    auto tangent = m;
    CHECK(GltfLoader::detail::generateTangents(tangent));
    for (const auto* result : { &flat,&tangent }) {
        CHECK(result->vertices.size() == 6 && result->skin.size() == 6);
        for (int k = 0; k < 6; ++k) {
            const auto& s = result->skin[result->indices[k]];
            CHECK(s.joints[0] == m.indices[k] && s.weights[0] == 0.75f && s.weights[1] == 0.25f);
        }
    }
    CHECK(argc == 2);
    auto model = GltfLoader::load(argv[1]);
    CHECK(validSkins(model) && model.skins.size() == 1 && model.skins[0].joints.size() == 41);
    Pose pose;
    int found = 0;
    for (const auto& n : model.nodes) {
        auto t = n.local;
        if (n.name == "head" || n.name == "upperarm.r" || n.name == "chest" ||
            n.name == "upperarm.l" || n.name == "lowerarm.r") {
            ++found;
            t = glm::rotate(t, 0.65f, glm::vec3(0, 0, 1));
        }
        pose.push_back(t);
    }
    CHECK(found == 5);
    auto solved = evaluatePose(model.nodes, model.skins, &pose);
    CHECK(solved);
    int meshes = 0;
    for (const auto& node : model.nodes) if (node.skin) {
        const auto& palette = solved->palettes[*node.skin];
        for (const auto& part : model.meshes[*node.mesh].primitives) {
            ++meshes;
            const auto& mesh = part.mesh;
            auto bounds = posedBounds(jointBounds(mesh), palette);
            CHECK(bounds.isValid());
            for (std::size_t i = 0; i < mesh.vertices.size(); ++i) {
                glm::vec4 p(0);
                const auto& v = mesh.skin[i];
                for (int k = 0; k < 4; ++k)
                    p += v.weights[k] * (palette[v.joints[k]] * glm::vec4(mesh.vertices[i].position, 1));
                for (int j = 0; j < 3; ++j)
                    CHECK(p[j] >= bounds.minimum[j] - 1e-5f && p[j] <= bounds.maximum[j] + 1e-5f);
            }
        }
    }
    CHECK(meshes == 6);
    return 0;
}