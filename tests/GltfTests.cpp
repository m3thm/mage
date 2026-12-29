#include <mage/assets/GltfLoader.h>
#include <mage/assets/ImageLoader.h>
#include <mage/core/ModelData.h>

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace {

    using namespace mage;

    bool nearFloat(float a, float b) {
        return std::fabs(a - b) <= 1e-5f;
    }

    bool nearVec2(const glm::vec2& a, const glm::vec2& b) {
        return nearFloat(a.x, b.x) && nearFloat(a.y, b.y);
    }

    bool nearVec3(const glm::vec3& a, const glm::vec3& b) {
        return nearFloat(a.x, b.x) && nearFloat(a.y, b.y) && nearFloat(a.z, b.z);
    }

    bool nearVec4(const glm::vec4& a, const glm::vec4& b) {
        return nearFloat(a.x, b.x) && nearFloat(a.y, b.y) &&
            nearFloat(a.z, b.z) && nearFloat(a.w, b.w);
    }

    bool isIdentity(const glm::mat4& matrix) {
        const glm::mat4 identity{ 1.0f };

        for (int column = 0; column < 4; ++column) {
            for (int row = 0; row < 4; ++row) {
                if (!nearFloat(matrix[column][row], identity[column][row])) {
                    return false;
                }
            }
        }

        return true;
    }

    struct TempDirectory {
        std::filesystem::path path;

        TempDirectory() {
            const auto tick = std::chrono::steady_clock::now().time_since_epoch().count();
            path = std::filesystem::temp_directory_path() /
                ("mage_gltf_tests_" + std::to_string(tick));
            std::filesystem::create_directories(path);
        }

        ~TempDirectory() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }

        TempDirectory(const TempDirectory&) = delete;
        TempDirectory& operator=(const TempDirectory&) = delete;
    };

    void writeTextFile(const std::filesystem::path& path, const std::string& content) {
        std::ofstream output(path, std::ios::binary);

        if (!output) {
            throw std::runtime_error("Cannot create test file: " + path.u8string());
        }

        output.write(content.data(), static_cast<std::streamsize>(content.size()));

        if (!output) {
            throw std::runtime_error("Cannot write test file: " + path.u8string());
        }
    }

    void writeBinaryFile(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes) {
        std::ofstream output(path, std::ios::binary);

        if (!output) {
            throw std::runtime_error("Cannot create test file: " + path.u8string());
        }

        if (!bytes.empty()) {
            output.write(
                reinterpret_cast<const char*>(bytes.data()),
                static_cast<std::streamsize>(bytes.size())
            );
        }

        if (!output) {
            throw std::runtime_error("Cannot write test file: " + path.u8string());
        }
    }

    class GltfBuilder {
    public:
        std::size_t addJoints(std::uint8_t id) {
            const std::uint8_t bytes[12] = { id,0,0,0,id,0,0,0,id,0,0,0 };
            const auto view = addView(bytes, sizeof(bytes));
            m_Accessors.push_back(Accessor{ view,5121,3,"VEC4",false,"" });
            return m_Accessors.size() - 1;
        }

        explicit GltfBuilder(std::filesystem::path basePath)
            : m_BasePath(std::move(basePath)),
              m_BinName(m_BasePath.filename().string() + ".bin") {
        }

        std::size_t addVec2(const std::vector<float>& values) {
            return addFloats(values, 2, "VEC2");
        }

        std::size_t addVec3(const std::vector<float>& values) {
            return addFloats(values, 3, "VEC3");
        }

        std::size_t addVec4(const std::vector<float>& values) {
            return addFloats(values, 4, "VEC4");
        }

        std::size_t addScalar(
            const std::vector<float>& values,
            const std::string& extraJson = ""
        ) {
            return addFloats(values, 1, "SCALAR", extraJson);
        }

        std::size_t addFloats(
            const std::vector<float>& values,
            std::size_t components,
            const char* type,
            const std::string& extraJson = ""
        ) {
            if (components == 0 || values.empty() || values.size() % components != 0) {
                throw std::runtime_error("Invalid float accessor fixture");
            }

            const std::size_t view = addView(values.data(), values.size() * sizeof(float));
            m_Accessors.push_back(Accessor{
                view,
                5126,
                values.size() / components,
                type,
                false,
                extraJson
            });

            return m_Accessors.size() - 1;
        }

        std::size_t addIndices(
            const std::vector<std::uint32_t>& values,
            std::uint32_t componentType = 5123
        ) {
            if (values.empty()) {
                throw std::runtime_error("Empty index accessor fixture");
            }

            std::vector<std::uint8_t> bytes;

            for (const std::uint32_t value : values) {
                if (componentType == 5121) {
                    if (value > 0xFFu) {
                        throw std::runtime_error("Index does not fit UNSIGNED_BYTE");
                    }
                    bytes.push_back(static_cast<std::uint8_t>(value));
                } else if (componentType == 5123) {
                    if (value > 0xFFFFu) {
                        throw std::runtime_error("Index does not fit UNSIGNED_SHORT");
                    }
                    bytes.push_back(static_cast<std::uint8_t>(value & 0xFFu));
                    bytes.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFFu));
                } else if (componentType == 5125) {
                    bytes.push_back(static_cast<std::uint8_t>(value & 0xFFu));
                    bytes.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFFu));
                    bytes.push_back(static_cast<std::uint8_t>((value >> 16) & 0xFFu));
                    bytes.push_back(static_cast<std::uint8_t>((value >> 24) & 0xFFu));
                } else {
                    throw std::runtime_error("Unsupported index accessor fixture type");
                }
            }

            const std::size_t view = addView(bytes.data(), bytes.size());
            m_Accessors.push_back(Accessor{
                view,
                componentType,
                values.size(),
                "SCALAR",
                false,
                ""
            });

            return m_Accessors.size() - 1;
        }

        std::size_t addImage(const std::vector<std::uint8_t>& bytes) {
            return addView(bytes.data(), bytes.size());
        }

        std::filesystem::path write(const std::string& body) {
            std::filesystem::path gltfPath = m_BasePath;
            gltfPath += ".gltf";

            std::filesystem::path binPath = m_BasePath;
            binPath += ".bin";

            writeBinaryFile(binPath, m_Buffer);
            writeTextFile(gltfPath, buildJson(body, false));

            return gltfPath;
        }

        std::filesystem::path writeGlb(const std::string& body) {
            std::string json = buildJson(body, true);

            while (json.size() % 4 != 0) {
                json.push_back(' ');
            }

            std::vector<std::uint8_t> binary = m_Buffer;

            while (binary.size() % 4 != 0) {
                binary.push_back(0);
            }

            const std::uint32_t totalLength = static_cast<std::uint32_t>(
                12 + 8 + json.size() + 8 + binary.size()
            );

            std::vector<std::uint8_t> glb;
            glb.reserve(totalLength);

            appendUint32(glb, 0x46546C67u); // "glTF"
            appendUint32(glb, 2u);
            appendUint32(glb, totalLength);

            appendUint32(glb, static_cast<std::uint32_t>(json.size()));
            appendUint32(glb, 0x4E4F534Au); // "JSON"
            glb.insert(glb.end(), json.begin(), json.end());

            appendUint32(glb, static_cast<std::uint32_t>(binary.size()));
            appendUint32(glb, 0x004E4942u); // "BIN\0"
            glb.insert(glb.end(), binary.begin(), binary.end());

            std::filesystem::path glbPath = m_BasePath;
            glbPath += ".glb";
            writeBinaryFile(glbPath, glb);

            return glbPath;
        }

    private:
        struct BufferView {
            std::size_t offset = 0;
            std::size_t length = 0;
        };

        struct Accessor {
            std::size_t view = 0;
            std::uint32_t componentType = 0;
            std::size_t count = 0;
            std::string type;
            bool normalized = false;
            std::string extraJson;
        };

        static void appendUint32(std::vector<std::uint8_t>& out, std::uint32_t value) {
            out.push_back(static_cast<std::uint8_t>(value & 0xFFu));
            out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFFu));
            out.push_back(static_cast<std::uint8_t>((value >> 16) & 0xFFu));
            out.push_back(static_cast<std::uint8_t>((value >> 24) & 0xFFu));
        }

        std::size_t addView(const void* data, std::size_t byteCount) {
            while (m_Buffer.size() % 4 != 0) {
                m_Buffer.push_back(0);
            }

            const std::size_t offset = m_Buffer.size();
            const auto* bytes = static_cast<const std::uint8_t*>(data);
            m_Buffer.insert(m_Buffer.end(), bytes, bytes + byteCount);
            m_Views.push_back(BufferView{ offset, byteCount });

            return m_Views.size() - 1;
        }

        std::string buildJson(const std::string& body, bool embeddedBuffer) const {
            std::ostringstream out;
            out << R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":)" << m_Buffer.size();

            if (!embeddedBuffer) {
                out << R"(,"uri":")" << m_BinName << '"';
            }

            out << R"(}],"bufferViews":[)";

            for (std::size_t i = 0; i < m_Views.size(); ++i) {
                if (i != 0) {
                    out << ',';
                }

                out << R"({"buffer":0,"byteOffset":)" << m_Views[i].offset
                    << R"(,"byteLength":)" << m_Views[i].length << '}';
            }

            out << R"(],"accessors":[)";

            for (std::size_t i = 0; i < m_Accessors.size(); ++i) {
                if (i != 0) {
                    out << ',';
                }

                const Accessor& accessor = m_Accessors[i];
                out << R"({"bufferView":)" << accessor.view
                    << R"(,"componentType":)" << accessor.componentType
                    << R"(,"count":)" << accessor.count
                    << R"(,"type":")" << accessor.type << '"';

                if (accessor.normalized) {
                    out << R"(,"normalized":true)";
                }

                if (!accessor.extraJson.empty()) {
                    out << ',' << accessor.extraJson;
                }

                out << '}';
            }

            out << ']';

            if (!body.empty()) {
                out << ',' << body;
            }

            out << '}';

            return out.str();
        }

        std::filesystem::path m_BasePath;
        std::string m_BinName;
        std::vector<std::uint8_t> m_Buffer;
        std::vector<BufferView> m_Views;
        std::vector<Accessor> m_Accessors;
    };

    std::string basicPrimitive(
        std::size_t position,
        std::size_t normal,
        std::optional<std::size_t> indices = std::nullopt
    ) {
        std::string primitive = R"({"attributes":{"POSITION":)" + std::to_string(position) +
            R"(,"NORMAL":)" + std::to_string(normal) + '}';

        if (indices.has_value()) {
            primitive += R"(,"indices":)" + std::to_string(*indices);
        }

        primitive += '}';
        return primitive;
    }

    std::string onePrimitiveScene(
        const std::string& primitiveJson,
        const std::string& extraDocument = ""
    ) {
        return std::string(R"("meshes":[{"primitives":[)") + primitiveJson + "]}]" +
            R"(,"nodes":[{"mesh":0}],"scenes":[{"nodes":[0]}],"scene":0)" + extraDocument;
    }

    void addTriangle(GltfBuilder& builder, std::size_t& position, std::size_t& normal) {
        position = builder.addVec3({
            0.0f, 0.0f, 0.0f,
            1.0f, 0.0f, 0.0f,
            0.0f, 1.0f, 0.0f
        });

        normal = builder.addVec3({
            0.0f, 0.0f, 1.0f,
            0.0f, 0.0f, 1.0f,
            0.0f, 0.0f, 1.0f
        });
    }

    class WarningCapture {
    public:
        WarningCapture() : m_OldBuffer(std::clog.rdbuf(m_Stream.rdbuf())) {
        }

        ~WarningCapture() {
            std::clog.rdbuf(m_OldBuffer);
        }

        WarningCapture(const WarningCapture&) = delete;
        WarningCapture& operator=(const WarningCapture&) = delete;

        std::string text() {
            std::clog.flush();
            return m_Stream.str();
        }

    private:
        std::ostringstream m_Stream;
        std::streambuf* m_OldBuffer = nullptr;
    };

    class TestRunner {
    public:
        int failures = 0;

        void expect(bool condition, const char* name) {
            if (!condition) {
                std::cerr << "FAILED: " << name << '\n';
                ++failures;
            }
        }

        void throwsContaining(
            const std::function<void()>& action,
            const std::string& expected,
            const char* name
        ) {
            try {
                action();
            } catch (const std::runtime_error& error) {
                const std::string message = error.what();

                if (message.find(expected) == std::string::npos) {
                    std::cerr << "FAILED: " << name << " (error did not contain '" << expected
                        << "': " << message << ")\n";
                    ++failures;
                }

                return;
            } catch (...) {
                std::cerr << "FAILED: " << name << " (threw a non-runtime_error)\n";
                ++failures;
                return;
            }

            std::cerr << "FAILED: " << name << " (did not throw)\n";
            ++failures;
        }
    };

    void testIndexedTriangle(const std::filesystem::path& root, TestRunner& test) {
        GltfBuilder builder(root / "indexed");

        const std::size_t position = builder.addVec3({
            0.0f, 0.0f, 0.0f,
            1.0f, 0.0f, 0.0f,
            0.0f, 1.0f, 0.0f
        });
        const std::size_t normal = builder.addVec3({
            0.0f, 0.0f, 2.0f,
            0.0f, 0.0f, 2.0f,
            0.0f, 0.0f, 2.0f
        });
        const std::size_t uv = builder.addVec2({
            0.0f, 0.0f,
            1.0f, 0.0f,
            0.0f, 1.0f
        });
        const std::size_t tangent = builder.addVec4({
            2.0f, 0.0f, 0.0f, 1.0f,
            2.0f, 0.0f, 0.0f, 1.0f,
            2.0f, 0.0f, 0.0f, 1.0f
        });
        const std::size_t indices = builder.addIndices({ 0, 1, 2 }, 5123);

        const std::string primitive =
            R"({"attributes":{"POSITION":)" + std::to_string(position) +
            R"(,"NORMAL":)" + std::to_string(normal) +
            R"(,"TEXCOORD_0":)" + std::to_string(uv) +
            R"(,"TANGENT":)" + std::to_string(tangent) +
            R"(},"indices":)" + std::to_string(indices) + '}';

        const ModelData model = GltfLoader::load(builder.write(onePrimitiveScene(primitive)));

        test.expect(model.meshes.size() == 1, "Indexed triangle creates one mesh");
        test.expect(model.meshes[0].primitives.size() == 1, "Indexed triangle creates one primitive");
        test.expect(model.materials.empty(), "Unassigned material does not create ModelMaterial");
        test.expect(model.nodes.size() == 1, "Indexed triangle creates one node");
        test.expect(model.nodes[0].mesh == 0, "Node references mesh 0");
        test.expect(isIdentity(model.nodes[0].world), "Node without transform has identity world matrix");

        const ModelPrimitive& primitiveData = model.meshes[0].primitives[0];
        test.expect(!primitiveData.material.has_value(), "Missing material is nullopt");

        const MeshData& mesh = primitiveData.mesh;
        test.expect(mesh.vertices.size() == 3, "Indexed triangle keeps three vertices");
        test.expect(
            mesh.indices.size() == 3 && mesh.indices[0] == 0 && mesh.indices[1] == 1 && mesh.indices[2] == 2,
            "16-bit indices are unpacked to uint32"
        );
        test.expect(
            mesh.submeshes.size() == 1 &&
            mesh.submeshes[0].firstIndex == 0 &&
            mesh.submeshes[0].indexCount == 3 &&
            mesh.submeshes[0].materialSlot == 0,
            "Indexed triangle creates one submesh"
        );
        test.expect(mesh.bounds.isValid(), "Indexed triangle bounds are valid");
        test.expect(
            nearVec3(mesh.bounds.minimum, glm::vec3{ 0.0f, 0.0f, 0.0f }) &&
            nearVec3(mesh.bounds.maximum, glm::vec3{ 1.0f, 1.0f, 0.0f }),
            "Indexed triangle bounds cover positions"
        );

        test.expect(nearVec3(mesh.vertices[1].position, glm::vec3{ 1.0f, 0.0f, 0.0f }), "Position is parsed");
        test.expect(nearVec3(mesh.vertices[2].normal, glm::vec3{ 0.0f, 0.0f, 1.0f }), "Normal is normalized");
        test.expect(nearVec2(mesh.vertices[2].uv, glm::vec2{ 0.0f, 1.0f }), "UV is parsed");
        test.expect(
            nearVec4(mesh.vertices[2].tangent, glm::vec4{ 1.0f, 0.0f, 0.0f, 1.0f }),
            "Tangent direction is normalized and w is preserved"
        );
    }

    void testNonIndexedTriangle(const std::filesystem::path& root, TestRunner& test) {
        GltfBuilder builder(root / "non_indexed");
        std::size_t position = 0;
        std::size_t normal = 0;
        addTriangle(builder, position, normal);

        const ModelData model = GltfLoader::load(
            builder.write(onePrimitiveScene(basicPrimitive(position, normal)))
        );

        test.expect(model.meshes.size() == 1 && model.meshes[0].primitives.size() == 1,
            "Non-indexed triangle creates one primitive");
        test.expect(model.nodes.size() == 1, "Non-indexed triangle creates one node");

        const ModelPrimitive& primitive = model.meshes[0].primitives[0];
        const MeshData& mesh = primitive.mesh;

        test.expect(mesh.vertices.size() == 3, "Non-indexed triangle keeps three vertices");
        test.expect(
            mesh.indices.size() == 3 && mesh.indices[0] == 0 && mesh.indices[1] == 1 && mesh.indices[2] == 2,
            "Non-indexed triangle gets sequential indices"
        );
        test.expect(mesh.submeshes.size() == 1 && mesh.submeshes[0].indexCount == 3,
            "Non-indexed triangle creates one submesh");
        test.expect(mesh.bounds.isValid(), "Non-indexed triangle bounds are valid");
        test.expect(nearVec2(mesh.vertices[0].uv, glm::vec2{ 0.0f, 0.0f }), "Missing UV defaults to zero");
        test.expect(nearVec4(mesh.vertices[0].tangent, glm::vec4{ 0.0f, 0.0f, 0.0f, 0.0f }),
            "Missing tangent defaults to zero");
        test.expect(!primitive.material.has_value(), "Missing material stays nullopt");
    }

    void testGlb(const std::filesystem::path& root, TestRunner& test) {
        GltfBuilder builder(root / "embedded");
        std::size_t position = 0;
        std::size_t normal = 0;
        addTriangle(builder, position, normal);

        const ModelData model = GltfLoader::load(
            builder.writeGlb(onePrimitiveScene(basicPrimitive(position, normal)))
        );

        test.expect(model.meshes.size() == 1 && model.meshes[0].primitives.size() == 1,
            "GLB creates one mesh and one primitive");
        test.expect(model.meshes[0].primitives[0].mesh.vertices.size() == 3,
            "GLB loads embedded buffer vertices");
        test.expect(
            model.meshes[0].primitives[0].mesh.indices.size() == 3,
            "GLB generates indices for a non-indexed triangle"
        );
    }

    void testSharedMeshHierarchy(const std::filesystem::path& root, TestRunner& test) {
        GltfBuilder builder(root / "hierarchy");
        std::size_t position = 0;
        std::size_t normal = 0;
        addTriangle(builder, position, normal);

        const std::string body =
            std::string(R"("meshes":[{"primitives":[)") + basicPrimitive(position, normal) + "]}]" +
            R"(,"nodes":[{"translation":[1,2,3],"children":[1]},{"mesh":0,"translation":[4,0,0],"children":[2]},{"mesh":0,"translation":[0,5,0],"scale":[2,2,2]}],"scenes":[{"nodes":[0]}],"scene":0)";

        const ModelData model = GltfLoader::load(builder.write(body));

        test.expect(model.meshes.size() == 1, "Shared mesh is stored once");
        test.expect(model.nodes.size() == 3, "Empty parent is retained");
        if (model.nodes.size() != 3) return;
        test.expect(!model.nodes[0].parent && !model.nodes[0].mesh &&
            model.nodes[1].parent == 0 && model.nodes[2].parent == 1,
            "Parents precede children");
        test.expect(model.nodes[1].mesh == 0 && model.nodes[2].mesh == 0,
            "Both renderable nodes reference the shared mesh");

        const glm::vec4 firstPoint = model.nodes[1].world * glm::vec4{ 1.0f, 0.0f, 0.0f, 1.0f };
        const glm::vec4 secondPoint = model.nodes[2].world * glm::vec4{ 1.0f, 0.0f, 0.0f, 1.0f };
        const glm::vec4 secondYPoint = model.nodes[2].world * glm::vec4{ 0.0f, 1.0f, 0.0f, 1.0f };

        test.expect(nearVec4(firstPoint, glm::vec4{ 6.0f, 2.0f, 3.0f, 1.0f }),
            "Child world translation includes parent translation");
        test.expect(nearVec4(secondPoint, glm::vec4{ 7.0f, 7.0f, 3.0f, 1.0f }),
            "Grandchild world transform includes translation and scale");
        test.expect(nearVec4(secondYPoint, glm::vec4{ 5.0f, 9.0f, 3.0f, 1.0f }),
            "Grandchild world transform applies its scale");

        GltfBuilder other(root / "matrix_roots");
        addTriangle(other, position, normal);
        const auto forest = GltfLoader::load(other.write(
            std::string(R"("meshes":[{"primitives":[)") + basicPrimitive(position, normal) + "]}]" +
            R"(,"nodes":[{"name":"Root","children":[1],"scale":[2,2,2]},)"
            R"({"mesh":0,"matrix":[1,0,0,0,0,1,0,0,0,0,1,0,3,0,0,1]},)"
            R"({"name":"Other"}],"scenes":[{"nodes":[0,2]}],"scene":0)"));
        const auto& nodes = forest.nodes;
        test.expect(nodes.size() == 3 && validateModelNodes(nodes, forest.meshes.size()),
            "Valid multi-root hierarchy");
        if (nodes.size() != 3) return;
        test.expect(nodes[0].name == "Root" && nodes[1].name.empty() &&
            nodes[2].name == "Other" && !nodes[0].parent && !nodes[2].parent &&
            nodes[1].parent == 0 && !nodes[2].mesh, "Root and child metadata");
        test.expect(nodes[1].local[3][0] == 3.0f && nodes[1].world[3][0] == 6.0f,
            "Parent scale acts on matrix translation");
        auto bad = nodes;
        for (std::size_t parent : {1u, 2u, 99u}) {
            bad[1].parent = parent;
            test.expect(!validateModelNodes(bad, 1), "Reject self, forward or missing parent");
        }
        bad = nodes;
        bad[1].mesh = 1;
        test.expect(!validateModelNodes(bad, 1), "Reject out-of-range mesh");
        bad = nodes;
        bad[1].world[3][0] = 3.0f;
        test.expect(!validateModelNodes(bad, 1), "Reject inconsistent world");
        bad = nodes;
        bad[2].local[0][3] = 1.0f;
        test.expect(!validateModelNodes(bad, 1), "Reject projective matrix");
    }

    // Generated 1x2 RGBA PNG: half-red on top, translucent blue below.
    const std::vector<std::uint8_t> testPng{
        137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 73, 72,
        68, 82, 0, 0, 0, 1, 0, 0, 0, 2, 8, 6, 0, 0,
        0, 153, 129, 182, 39, 0, 0, 0, 16, 73, 68, 65, 84, 120,
        156, 99, 104, 96, 96, 248, 207, 0, 196, 14, 0, 12, 194, 2,
        191, 226, 54, 114, 192, 0, 0, 0, 0, 73, 69, 78, 68, 174,
        66, 96, 130,
    };

    void testTangentFrames(const std::filesystem::path& root, TestRunner& test) {
        writeBinaryFile(root / "frame.png", testPng);
        const auto load = [&](bool collapsed, float authoredSign, bool zeroArea = false) {
            GltfBuilder builder(root / "frames");
            builder.addVec3({ 0,0,0, 1,0,0, 0,1,0, zeroArea ? 0.0f : 1.0f,1,0 });
            builder.addVec3({ 0,0,1, 0,0,1, 0,0,1, 0,0,1 });
            builder.addVec2({ 0,0, 1,0, 0,1, collapsed ? 1.0f : 0.0f,0 });
            builder.addIndices({ 0,1,2, 2,1,3 }, 5123);
            std::string attributes = R"("POSITION":0,"NORMAL":1,"TEXCOORD_0":2)";
            if (authoredSign != 0) {
                builder.addVec4({ 1,0,0,authoredSign, 1,0,0,authoredSign,
                    1,0,0,authoredSign, 1,0,0,authoredSign });
                attributes += R"(,"TANGENT":4)";
            }
            const auto body = onePrimitiveScene(
                R"({"attributes":{)" + attributes + R"(},"indices":3,"material":0})",
                R"(,"materials":[{"normalTexture":{"index":0,"scale":0.3}}],)"
                R"("textures":[{"source":0}],"images":[{"uri":"frame.png"}])");
            auto model = GltfLoader::load(builder.write(body));
            return std::move(model.meshes.at(0).primitives.at(0).mesh);
        };

        const auto split = load(false, 0);
        test.expect(split.vertices.size() == 6 && split.indices.size() == 6 &&
            split.indices[1] != split.indices[4] && split.indices[2] != split.indices[3],
            "Shared mirrored corners split without changing the triangle count");
        const auto& a = split.vertices.at(split.indices.at(1));
        const auto& b = split.vertices.at(split.indices.at(4));
        test.expect(nearVec3(a.position, b.position) && a.tangent.w == -b.tangent.w &&
            std::abs(a.tangent.w) == 1.0f && nearFloat(glm::dot(a.normal, glm::vec3(a.tangent)), 0.0f),
            "Opposite UV orientations retain opposite handedness");

        const auto authored = load(false, -1);
        test.expect(authored.vertices.size() == 4 && authored.vertices[0].tangent.w == -1.0f,
            "Authored tangents take precedence");
        test.throwsContaining([&] { load(false, 0.5f); }, "invalid TANGENT", "Reject invalid sign");

        WarningCapture capture;
        const auto collapsed = load(true, 0);
        const auto flat = load(false, 0, true);
        test.expect(collapsed.vertices.at(0).tangent.w == 0 && flat.vertices.at(0).tangent.w == 0 &&
            capture.text().find("geometric normals") != std::string::npos,
            "Degenerate UVs or positions disable generated tangents safely");
    }

    void testTextures(const std::filesystem::path& root, TestRunner& test) {
        GltfBuilder builder(root / "textures");
        std::size_t position = 0;
        std::size_t normal = 0;
        addTriangle(builder, position, normal);
        const auto uv = builder.addVec2({ 0, 0, 1, 0, 0, 1 });
        const auto view = builder.addImage(testPng);
        const auto primitive = R"({"attributes":{"POSITION":)" + std::to_string(position) +
            R"(,"NORMAL":)" + std::to_string(normal) +
            R"(,"TEXCOORD_0":)" + std::to_string(uv) + R"(},"material":0})";

        const auto scene = [&](const std::string& image, const std::string& sampler = "{}",
            const std::string& index = "0") {
            return onePrimitiveScene(primitive,
                R"(,"materials":[{"pbrMetallicRoughness":{"baseColorTexture":{"index":)" + index +
                R"(},"metallicRoughnessTexture":{"index":0}},"normalTexture":{"index":1},)"
                R"("occlusionTexture":{"index":0,"strength":0.25},"emissiveTexture":{"index":0,"texCoord":1}}],)"
                R"("textures":[{"source":0},{"source":0,"sampler":0}],"samplers":[)" + sampler +
                R"(],"images":[)" + image + "]");
        };
        const std::string embedded = R"({"mimeType":"image/png","bufferView":)" +
            std::to_string(view) + "}";
        const std::string uri =
            R"({"uri":"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAEAAAACCAYAAACZgbYnAAAAEElEQVR4nGNoYGD4zwDEDgAMwgK/4jZywAAAAABJRU5ErkJggg=="})";
        const std::string sampler =
            R"({"wrapS":33071,"wrapT":33648,"minFilter":9987,"magFilter":9728})";

        WarningCapture capture;
        const auto model = GltfLoader::load(builder.writeGlb(scene(embedded, sampler)));
        const auto& mat = model.materials.at(0);
        test.expect(model.images.size() == 1 && model.textures.size() == 2 &&
            model.textures.at(0).image == model.textures.at(1).image, "Shared GLB image");
        test.expect(mat.baseColorTexture && mat.emissiveTexture && mat.normalTexture &&
            mat.metallicRoughnessTexture && mat.occlusionTexture &&
            mat.baseColorTexture->encoding == TextureEncoding::SRGB &&
            mat.emissiveTexture->encoding == TextureEncoding::SRGB &&
            mat.normalTexture->encoding == TextureEncoding::Linear &&
            mat.metallicRoughnessTexture->encoding == TextureEncoding::Linear &&
            mat.occlusionTexture->encoding == TextureEncoding::Linear &&
            mat.normalTexture->texture != mat.baseColorTexture->texture &&
            mat.emissiveTexture->texCoord == 1 && nearFloat(mat.occlusionStrength, 0.25f),
            "Five material slots preserve sampling semantics");
        test.expect(capture.text().find("only TEXCOORD_0") != std::string::npos,
            "Unsupported UV set is diagnosed");
        const auto& defaults = model.textures.at(0).sampler;
        const auto& custom = model.textures.at(1).sampler;
        test.expect(defaults.wrapT == ModelWrap::Repeat && defaults.minFilter == ModelFilter::Unspecified &&
            custom.wrapS == ModelWrap::ClampToEdge && custom.wrapT == ModelWrap::MirroredRepeat &&
            custom.minFilter == ModelFilter::LinearMipLinear && custom.magFilter == ModelFilter::Nearest,
            "Sampler defaults and overrides");

        const auto data = GltfLoader::load(builder.write(scene(uri)));
        const std::vector<std::uint8_t> pixels{ 128, 0, 0, 255, 0, 0, 255, 64 };
        test.expect(data.images.at(0).pixels == pixels && model.images.at(0).pixels == pixels &&
            model.images.at(0).width == 1 && model.images.at(0).height == 2,
            "Top-first straight RGBA survives data URI and GLB");

        const auto reject = [&](const std::string& body, const char* reason) {
            test.throwsContaining([&] { GltfLoader::load(builder.write(body)); }, reason, reason);
        };
        reject(scene(uri, "{}", "9"), "failed to parse");
        reject(scene(uri, "{}", "-1"), "texture field: index");
        reject(scene(uri, "{}", "0.5"), "texture field: index");
        reject(scene(uri, R"({"minFilter":0})"), "texture field: minFilter");
        auto missingIndex = scene(uri);
        missingIndex.erase(missingIndex.find(R"("index":0)"), 9);
        reject(missingIndex, "texture field: baseColorTexture");
        const auto extras = scene(uri) +
            R"(,"extras":{"materials":[{"normalTexture":{"index":-1}}],"name":"} ] \" ["})";
        test.expect(GltfLoader::load(builder.write(extras)).images.size() == 1,
            "Unrelated extras and escaped quotes are skipped");
        test.throwsContaining([&] {
            ImageLoader::decodeRGBA8(testPng.data(), testPng.size(), TextureEncoding::Linear,
                ImageLoader::RowOrder::TopFirst, 7);
        }, "budget", "Reject images exceeding decoded byte limit");
        reject(scene(uri, R"({"magFilter":9987})"), "magFilter");
        reject(scene(uri, R"({"wrapS":42})"), "wrap mode");
        reject(scene(uri, R"({"minFilter":42})"), "minFilter");
        reject(scene(R"({"uri":"data:image/png;base64,AAA!"})"), "base64");
        reject(scene(R"({"uri":"data:image/png;base64,QUJD"})"), "PNG or JPEG");
        reject(scene(R"({"uri":"%2e%2e/escape.png"})"), "outside model directory");
        reject(scene(R"({"uri":"missing.png"})"), "Missing image");
        reject(scene(R"({"bufferView":)" + std::to_string(view) + "}"), "mimeType");
        reject(scene(R"({"mimeType":"image/jpeg","bufferView":)" + std::to_string(view) + "}"),
            "MIME type");
    }

    void testMaterialParsing(const std::filesystem::path& root, TestRunner& test) {
        writeBinaryFile(root / "normal map.png", testPng);
        GltfBuilder builder(root / "materials");
        std::size_t position = 0;
        std::size_t normal = 0;
        addTriangle(builder, position, normal);
        const std::size_t indices = builder.addIndices({ 0, 1, 2 }, 5123);

        const std::string primitive =
            R"({"attributes":{"POSITION":)" + std::to_string(position) +
            R"(,"NORMAL":)" + std::to_string(normal) +
            R"(},"indices":)" + std::to_string(indices) + R"(,"material":0})";

        const std::string body =
            std::string(R"("meshes":[{"primitives":[)") + primitive + ',' + primitive + "]}]" +
            R"(,"nodes":[{"mesh":0}],"scenes":[{"nodes":[0]}],"scene":0)" +
            R"(,"materials":[{"name":"painted","pbrMetallicRoughness":{"baseColorFactor":[0.25,0.5,0.75,0.8],"metallicFactor":0.3,"roughnessFactor":0.7},"emissiveFactor":[0.1,0.2,0.3],"normalTexture":{"index":0,"scale":0.75},"alphaMode":"MASK","alphaCutoff":0.25,"doubleSided":true}],"textures":[{"source":0}],"images":[{"uri":"normal%20map.png"}])";

        std::string warnings;
        ModelData model;

        {
            WarningCapture capture;
            model = GltfLoader::load(builder.write(body));
            warnings = capture.text();
        }

        test.expect(model.meshes.size() == 1 && model.meshes[0].primitives.size() == 2,
            "Two-primitive mesh is parsed");
        test.expect(model.materials.size() == 1, "Shared material is stored once");
        test.expect(
            model.meshes[0].primitives[0].material.has_value() &&
            *model.meshes[0].primitives[0].material == 0 &&
            model.meshes[0].primitives[1].material.has_value() &&
            *model.meshes[0].primitives[1].material == 0,
            "Both primitives reference material 0"
        );

        const ModelMaterial& material = model.materials[0];
        test.expect(
            nearFloat(material.baseColorFactor.r, 0.25f) &&
            nearFloat(material.baseColorFactor.g, 0.5f) &&
            nearFloat(material.baseColorFactor.b, 0.75f) &&
            nearFloat(material.baseColorFactor.a, 0.8f),
            "Base colour factor is parsed"
        );
        test.expect(
            nearFloat(material.emissiveFactor.r, 0.1f) &&
            nearFloat(material.emissiveFactor.g, 0.2f) &&
            nearFloat(material.emissiveFactor.b, 0.3f),
            "Emissive factor is parsed"
        );
        test.expect(nearFloat(material.metallicFactor, 0.3f), "Metallic factor is parsed");
        test.expect(nearFloat(material.roughnessFactor, 0.7f), "Roughness factor is parsed");
        test.expect(nearFloat(material.normalScale, 0.75f), "Normal scale is parsed");
        test.expect(material.alphaMode == ModelAlphaMode::Mask, "Alpha mode MASK is parsed");
        test.expect(nearFloat(material.alphaCutoff, 0.25f), "Alpha cutoff is parsed");
        test.expect(material.doubleSided, "Double-sided flag is parsed");
        test.expect(material.normalTexture && model.images.size() == 1 &&
            model.images.front().pixels.at(0) == 128, "Relative image URI with escaped space");
        test.expect(warnings.find("no TEXCOORD_0") != std::string::npos, "Missing UV warning");
    }

    void testDefaultMaterial(const std::filesystem::path& root, TestRunner& test) {
        GltfBuilder builder(root / "default_material");
        std::size_t position = 0;
        std::size_t normal = 0;
        addTriangle(builder, position, normal);

        const std::string primitive =
            R"({"attributes":{"POSITION":)" + std::to_string(position) +
            R"(,"NORMAL":)" + std::to_string(normal) + R"(},"material":0})";

        const ModelData model = GltfLoader::load(
            builder.write(onePrimitiveScene(primitive, R"(,"materials":[{}])"))
        );

        test.expect(model.materials.size() == 1, "Empty material object is parsed");
        const ModelMaterial& material = model.materials[0];

        test.expect(nearVec4(material.baseColorFactor, glm::vec4{ 1.0f }), "Default base colour is white");
        test.expect(nearVec3(material.emissiveFactor, glm::vec3{ 0.0f }), "Default emissive is black");
        test.expect(nearFloat(material.metallicFactor, 1.0f), "Default metallic factor is 1");
        test.expect(nearFloat(material.roughnessFactor, 1.0f), "Default roughness factor is 1");
        test.expect(nearFloat(material.normalScale, 1.0f), "Default normal scale is 1");
        test.expect(material.alphaMode == ModelAlphaMode::Opaque, "Default alpha mode is OPAQUE");
        test.expect(nearFloat(material.alphaCutoff, 0.5f), "Default alpha cutoff is 0.5");
        test.expect(!material.doubleSided, "Default material is single-sided");
    }

    void testAlphaCutoffAboveOne(const std::filesystem::path& root, TestRunner& test) {
        GltfBuilder builder(root / "alpha_cutoff_above_one");
        std::size_t position = 0;
        std::size_t normal = 0;
        addTriangle(builder, position, normal);

        const std::string primitive =
            R"({"attributes":{"POSITION":)" + std::to_string(position) +
            R"(,"NORMAL":)" + std::to_string(normal) + R"(},"material":0})";

        const ModelData model = GltfLoader::load(builder.write(onePrimitiveScene(
            primitive,
            R"(,"materials":[{"alphaMode":"MASK","alphaCutoff":1.5}])"
        )));

        test.expect(model.materials.size() == 1,
            "Material with alphaCutoff above 1 is parsed");

        if (!model.materials.empty()) {
            const ModelMaterial& material = model.materials[0];
            test.expect(material.alphaMode == ModelAlphaMode::Mask,
                "Alpha cutoff test material uses MASK");
            test.expect(nearFloat(material.alphaCutoff, 1.5f),
                "Alpha cutoff above 1 is preserved");
        }
    }

    void testRejections(const std::filesystem::path& root, TestRunner& test) {
        {
            GltfBuilder builder(root / "reject_mode");
            std::size_t position = 0;
            std::size_t normal = 0;
            addTriangle(builder, position, normal);
            const std::size_t indices = builder.addIndices({ 0, 1, 2 }, 5123);
            const std::string primitive =
                R"({"attributes":{"POSITION":)" + std::to_string(position) +
                R"(,"NORMAL":)" + std::to_string(normal) +
                R"(},"indices":)" + std::to_string(indices) + R"(,"mode":5})";

            const auto path = builder.write(onePrimitiveScene(primitive));
            test.throwsContaining(
                [&path] { (void)GltfLoader::load(path); },
                "TRIANGLE_STRIP",
                "Rejects non-triangle primitive mode"
            );
        }

        {
            GltfBuilder builder(root / "flat_normal");
            const std::size_t position = builder.addVec3({
                0.0f, 0.0f, 0.0f,
                1.0f, 0.0f, 0.0f,
                0.0f, 1.0f, 0.0f
            });
            const std::string primitive =
                R"({"attributes":{"POSITION":)" + std::to_string(position) + "}}";

            const auto path = builder.write(onePrimitiveScene(primitive));
            const auto model = GltfLoader::load(path);
            const auto& mesh = model.meshes.at(0).primitives.at(0).mesh;
            test.expect(nearVec3(mesh.vertices.at(0).normal, glm::vec3(0, 0, 1)),
                "Missing normals use flat face normals");
        }

        {
            GltfBuilder builder(root / "reject_missing_position");
            const std::size_t normal = builder.addVec3({
                0.0f, 0.0f, 1.0f,
                0.0f, 0.0f, 1.0f,
                0.0f, 0.0f, 1.0f
            });
            const std::string primitive =
                R"({"attributes":{"NORMAL":)" + std::to_string(normal) + "}}";

            const auto path = builder.write(onePrimitiveScene(primitive));
            test.throwsContaining(
                [&path] { (void)GltfLoader::load(path); },
                "POSITION",
                "Rejects missing positions"
            );
        }

        {
            GltfBuilder builder(root / "reject_index_range");
            std::size_t position = 0;
            std::size_t normal = 0;
            addTriangle(builder, position, normal);
            const std::size_t indices = builder.addIndices({ 0, 1, 3 }, 5123);

            const auto path = builder.write(
                onePrimitiveScene(basicPrimitive(position, normal, indices))
            );
            test.throwsContaining(
                [&path] { (void)GltfLoader::load(path); },
                "failed to validate",
                "Rejects out-of-range index"
            );
        }

        {
            GltfBuilder builder(root / "reject_required_extension");
            std::size_t position = 0;
            std::size_t normal = 0;
            addTriangle(builder, position, normal);

            const auto path = builder.write(onePrimitiveScene(
                basicPrimitive(position, normal),
                R"(,"extensionsUsed":["KHR_draco_mesh_compression"],"extensionsRequired":["KHR_draco_mesh_compression"])"
            ));
            test.throwsContaining(
                [&path] { (void)GltfLoader::load(path); },
                "KHR_draco_mesh_compression",
                "Rejects unsupported required extension naming it"
            );
        }

        {
            const auto path = root / "malformed.gltf";
            writeTextFile(path, R"({ "asset": { this is not valid json )");
            test.throwsContaining(
                [&path] { (void)GltfLoader::load(path); },
                "invalid JSON",
                "Rejects malformed glTF JSON"
            );
        }

        {
            GltfBuilder builder(root / "reject_zero_normal");
            const std::size_t position = builder.addVec3({
                0.0f, 0.0f, 0.0f,
                1.0f, 0.0f, 0.0f,
                0.0f, 1.0f, 0.0f
            });
            const std::size_t normal = builder.addVec3({
                0.0f, 0.0f, 0.0f,
                0.0f, 0.0f, 1.0f,
                0.0f, 0.0f, 1.0f
            });

            const auto path = builder.write(onePrimitiveScene(basicPrimitive(position, normal)));
            test.throwsContaining(
                [&path] { (void)GltfLoader::load(path); },
                "zero-length",
                "Rejects zero-length normal"
            );
        }

        const auto loadSkin = [&](int count, int id, float weight, bool extra, bool missing) {
            GltfBuilder b(root / "skin");
            std::size_t pos = 0, norm = 0;
            addTriangle(b, pos, norm);
            b.addJoints(static_cast<std::uint8_t>(id));
            b.addVec4({ weight,0,0,0,weight,0,0,0,weight,0,0,0 });
            std::string attrs = R"("POSITION":0,"NORMAL":1,"JOINTS_0":2)";
            if (!missing) attrs += R"(,"WEIGHTS_0":3)";
            if (extra) attrs += R"(,"JOINTS_1":2,"WEIGHTS_1":3)";
            std::string ids, nodes = R"({"mesh":0,"skin":0})";
            for (int j = 1; j <= count; ++j) {
                ids += (j == 1 ? "" : ",") + std::to_string(j);
                nodes += ",{}";
            }
            auto doc = std::string(R"("meshes":[{"primitives":[{"attributes":{)") + attrs +
                R"(}}]}],"nodes":[)" + nodes + R"(],"skins":[{"joints":[)" + ids +
                R"(]}],"scenes":[{"nodes":[0,)" + ids + "]}]," + R"("scene":0)";
            return GltfLoader::load(b.write(doc));
            };
        auto ok = loadSkin(1, 0, 0.25f, false, false);
        test.expect(ok.skins.size() == 1 && ok.skins[0].joints[0] == 1 &&
            ok.meshes[0].primitives[0].mesh.skin.at(0).weights[0] == 1,
            "Skin remapping and weight normalization");
        const auto rejectSkin = [&](int count, int id, float w, bool extra, bool missing, const char* name) {
            test.throwsContaining([&] {loadSkin(count, id, w, extra, missing); }, "", name);
            };
        rejectSkin(129, 0, 1, false, false, "129 joints");
        rejectSkin(1, 1, 1, false, false, "bad joint");
        rejectSkin(1, 0, 0, false, false, "zero sum");
        rejectSkin(1, 0, -1, false, false, "negative weight");
        rejectSkin(1, 0, 1.2f, false, false, "weight above one");
        rejectSkin(1, 0, std::numeric_limits<float>::quiet_NaN(), false, false, "NaN");
        rejectSkin(1, 0, std::numeric_limits<float>::infinity(), false, false, "infinity");
        rejectSkin(1, 0, 1, true, false, "second set");
        rejectSkin(1, 0, 1, false, true, "missing weights");
    }

    void testAnimationIgnored(const std::filesystem::path& root, TestRunner& test) {
        GltfBuilder builder(root / "animation");
        std::size_t position = 0;
        std::size_t normal = 0;
        addTriangle(builder, position, normal);

        const std::size_t time = builder.addScalar(
            { 0.0f },
            R"("min":[0.0],"max":[0.0])"
        );
        const std::size_t translation = builder.addVec3({ 5.0f, 6.0f, 7.0f });

        const std::string body =
            std::string(R"("meshes":[{"primitives":[)") + basicPrimitive(position, normal) + "]}]" +
            R"(,"nodes":[{"mesh":0,"translation":[1,2,3]}],"scenes":[{"nodes":[0]}],"scene":0)" +
            R"(,"animations":[{"channels":[{"sampler":0,"target":{"node":0,"path":"translation"}}],"samplers":[{"input":)" +
            std::to_string(time) + R"(,"output":)" + std::to_string(translation) + "}]}]";

        std::string warnings;
        ModelData model;

        {
            WarningCapture capture;
            model = GltfLoader::load(builder.write(body));
            warnings = capture.text();
        }

        test.expect(model.meshes.size() == 1 && model.nodes.size() == 1,
            "Animation asset still loads its static mesh and node");
        test.expect(warnings.find("animation") != std::string::npos,
            "Animation emits a warning");

        const glm::vec4 origin = model.nodes[0].world * glm::vec4{ 0.0f, 0.0f, 0.0f, 1.0f };
        test.expect(nearVec4(origin, glm::vec4{ 1.0f, 2.0f, 3.0f, 1.0f }),
            "Animation does not overwrite the static node transform");
    }

}

int main() {
    TempDirectory temp;
    TestRunner test;

    testIndexedTriangle(temp.path, test);
    testNonIndexedTriangle(temp.path, test);
    testGlb(temp.path, test);
    testSharedMeshHierarchy(temp.path, test);
    testMaterialParsing(temp.path, test);
    testTextures(temp.path, test);
    testTangentFrames(temp.path, test);
    testDefaultMaterial(temp.path, test);
    testAlphaCutoffAboveOne(temp.path, test);
    testRejections(temp.path, test);
    testAnimationIgnored(temp.path, test);

    std::cout << "Failures: " << test.failures << '\n';
    return test.failures == 0 ? 0 : 1;
}
