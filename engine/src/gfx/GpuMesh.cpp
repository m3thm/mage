#include <mage/gfx/GpuMesh.h>
#include <mage/core/Skinning.h>
#include <mage/core/Log.h>

#include <glad/glad.h>

#include <limits>
#include <cstdint>
#include <utility>

namespace mage {
    static bool canUpload(const MeshData& data) {
        if (data.vertices.empty() || data.indices.empty() || data.submeshes.empty() || 
            !data.bounds.isValid()) {
            return false;
        }

        if (data.indices.size() % 3 != 0) {
            return false;
        }

        const auto maxDrawCount = static_cast<std::size_t>(std::numeric_limits<GLsizei>::max());
        const auto maxBufferBytes = static_cast<std::size_t>(std::numeric_limits<GLsizeiptr>::max());

        if (data.indices.size() > maxDrawCount || data.vertices.size() > maxBufferBytes / sizeof(Vertex) || 
            data.indices.size() > maxBufferBytes / sizeof(std::uint32_t)) {
            return false;
        }

        for (const auto index : data.indices) {
            if (index >= data.vertices.size()) {
                return false;
            }
        }

        for (const auto& section : data.submeshes) {
            const std::size_t first = section.firstIndex;
            const std::size_t count = section.indexCount;

            if (first > data.indices.size() ||
                count == 0 ||
                count > data.indices.size() - first ||
                first % 3 != 0 ||
                count % 3 != 0) {
                return false;
            }
        }

        for (const auto& vertex : data.vertices) {
            if (!glm::all(glm::greaterThanEqual(
                vertex.position, data.bounds.minimum)) || 
                !glm::all(glm::lessThanEqual(vertex.position, data.bounds.maximum))) {
                return false;
            }
        }

        return true;
    }

    GpuMesh::GpuMesh(const MeshData& data) {
        if (!canUpload(data)) {
            Log::error("Invalid mesh upload data");
            return;
        }

        m_Submeshes = data.submeshes;

        if (!data.skin.empty()) {
            if (!validStream(data, MaxJoints)) return;
            m_Boxes = jointBounds(data);
        }

        m_Bounds = data.bounds;

        if (glGetError() != GL_NO_ERROR) {
            Log::error("OpenGL error pending before mesh upload");
            release();
            return;
        }

        glGenVertexArrays(1, &m_VertexArray);

        unsigned int buffers[2]{};
        glGenBuffers(2, buffers);

        m_VertexBuffer = buffers[0];
        m_IndexBuffer = buffers[1];

        if (m_VertexArray == 0 || m_VertexBuffer == 0 || m_IndexBuffer == 0) {
            Log::error("Could not allocate mesh objects");
            release();
            return;
        }
        // upload vertex data
        glBindVertexArray(m_VertexArray);
        glBindBuffer(GL_ARRAY_BUFFER, m_VertexBuffer);

        const auto vertexBytes = static_cast<GLsizeiptr>(data.vertices.size() * sizeof(Vertex));

        glBufferData(GL_ARRAY_BUFFER, vertexBytes, data.vertices.data(), GL_STATIC_DRAW);

        // upload index data
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_IndexBuffer);

        const auto indexBytes = static_cast<GLsizeiptr>(data.indices.size() * sizeof(std::uint32_t));

        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indexBytes, data.indices.data(), GL_STATIC_DRAW);

        // configure the vertex layout
        struct Attribute {
            GLuint location;
            GLint components;
            std::size_t offset;
        };

        constexpr Attribute attributes[] = {
            { 0, 3, offsetof(Vertex, position) },
            { 1, 3, offsetof(Vertex, normal) },
            { 2, 2, offsetof(Vertex, uv) },
            { 3, 4, offsetof(Vertex, tangent) }
        };

        constexpr auto stride = static_cast<GLsizei>(sizeof(Vertex));

        for (const Attribute& attribute : attributes) {
            glVertexAttribPointer(
                attribute.location, attribute.components,
                GL_FLOAT, GL_FALSE, stride,
                reinterpret_cast<const void*>(attribute.offset));

            glEnableVertexAttribArray(attribute.location);
        }

        if (!data.skin.empty()) {
            glGenBuffers(1, &m_SkinBuffer);
            if (!m_SkinBuffer) { glBindVertexArray(0); release(); return; }
            glBindBuffer(GL_ARRAY_BUFFER, m_SkinBuffer);
            glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(data.skin.size() * sizeof(VertexSkin)),
                data.skin.data(), GL_STATIC_DRAW);
            glVertexAttribIPointer(4, 4, GL_UNSIGNED_SHORT, sizeof(VertexSkin), nullptr);
            glEnableVertexAttribArray(4);
            glVertexAttribPointer(5, 4, GL_FLOAT, GL_FALSE, sizeof(VertexSkin),
                reinterpret_cast<const void*>(offsetof(VertexSkin, weights)));
            glEnableVertexAttribArray(5);
        }
        glBindVertexArray(0);

        glBindBuffer(GL_ARRAY_BUFFER, 0);

        if (glGetError() != GL_NO_ERROR) {
            Log::error("Mesh buffer upload failed");
            release();
            return;
        }
    }

    void GpuMesh::release() noexcept {
        if (m_VertexArray != 0) {
            glDeleteVertexArrays(1, &m_VertexArray);
        }

        if (m_VertexBuffer != 0 || m_IndexBuffer != 0) {
            const unsigned int buffers[] = { m_VertexBuffer, m_IndexBuffer };

            glDeleteBuffers(2, buffers);
        }

        m_VertexArray = 0;
        if (m_SkinBuffer) glDeleteBuffers(1, &m_SkinBuffer);
        m_SkinBuffer = 0;
        m_Boxes.clear();
        m_VertexBuffer = 0;
        m_IndexBuffer = 0;

        m_Submeshes.clear();
        m_Bounds = AABB{};
    }

    GpuMesh::~GpuMesh() {
        release();
    }

    void GpuMesh::takeOwnership(GpuMesh& other) noexcept {
        m_VertexArray = std::exchange(other.m_VertexArray, 0u);
        m_SkinBuffer = std::exchange(other.m_SkinBuffer, 0u);
        m_Boxes.swap(other.m_Boxes);
        m_VertexBuffer = std::exchange(other.m_VertexBuffer, 0u);
        m_IndexBuffer = std::exchange(other.m_IndexBuffer, 0u);

        m_Bounds = other.m_Bounds;
        other.m_Bounds = AABB{};

        m_Submeshes.swap(other.m_Submeshes);
    }

    GpuMesh::GpuMesh(GpuMesh&& other) noexcept {
        takeOwnership(other);
    }

    GpuMesh& GpuMesh::operator=(GpuMesh&& other) noexcept {
        if (this != &other) {
            release();
            takeOwnership(other);
        }

        return *this;
    }

    bool GpuMesh::isValid() const {
        return m_VertexArray != 0 && m_VertexBuffer != 0 && m_IndexBuffer != 0 && !m_Submeshes.empty();
    }

    const AABB& GpuMesh::getBounds() const {
        return m_Bounds;
    }

    const std::vector<Submesh>& GpuMesh::getSubmeshes() const {
        return m_Submeshes;
    }

    void GpuMesh::bind() const {
        if (!isValid()) {
            Log::error("Cannot bind invalid mesh");
            return;
        }

        glBindVertexArray(m_VertexArray);
    }

    void GpuMesh::drawBoundSubmesh(std::size_t submeshIndex) const {
        if (!isValid() || submeshIndex >= m_Submeshes.size()) {
            Log::error("Invalid submesh draw request");
            return;
        }

        const Submesh& section = m_Submeshes[submeshIndex];
        const auto byteOffset = static_cast<std::uintptr_t>(section.firstIndex) * sizeof(std::uint32_t);

        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(section.indexCount), GL_UNSIGNED_INT, reinterpret_cast<const void*>(byteOffset));
    }

    void GpuMesh::drawSubmesh(std::size_t submeshIndex) const {
        if (!isValid() || submeshIndex >= m_Submeshes.size()) {
            Log::error("Invalid submesh draw request");
            return;
        }

        bind();
        drawBoundSubmesh(submeshIndex);
    }
}