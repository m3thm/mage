#include <mage/gfx/DebugLineRenderer.h>
#include <mage/core/Log.h>

#include <glad/glad.h>

#include <cassert>
#include <cmath>
#include <cstddef>
#include <limits>
#include <type_traits>

namespace mage::gfx {

    namespace {

        constexpr const char* lineVertexSource = R"GLSL(
#version 330 core

layout(location = 0) in vec3 vertexPosition;
layout(location = 1) in vec3 vertexColor;

uniform mat4 uViewProjection;

out vec3 lineColor;

void main() {
    gl_Position = uViewProjection * vec4(vertexPosition, 1.0);

    lineColor = vertexColor;
}
)GLSL";

        constexpr const char* lineFragmentSource = R"GLSL(
#version 330 core

in vec3 lineColor;

out vec4 fragmentColor;

void main() {
    fragmentColor = vec4(lineColor, 1.0);
}
)GLSL";

        bool isFinitePoint(const glm::vec3& value) noexcept {
            return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
        }

        bool isValidColor(const glm::vec3& color) noexcept {
            return isFinitePoint(color) && color.x >= 0.0f && color.y >= 0.0f && color.z >= 0.0f;
        }
    }

    DebugLineRenderer::~DebugLineRenderer() {
        shutdown();
    }

    bool DebugLineRenderer::init() {
        static_assert(std::is_standard_layout_v<LineVertex>, "LineVertex must have a standard layout");
        static_assert(std::is_trivially_copyable_v<LineVertex>, "LineVertex must be trivially copyable");
        static_assert(sizeof(LineVertex) == 24, "Unexpected debug line vertex size");
        static_assert(offsetof(LineVertex, color) == 12, "Unexpected debug line color offset");

        if (m_Initialized) {
            Log::error("Debug line renderer is already initialized");
            return false;
        }

        m_Shader = ShaderProgram::fromSources(lineVertexSource, lineFragmentSource);

        if (!m_Shader.isValid()) {
            Log::error("Failed to create debug line shader");
            return false;
        }

        if (glGetError() != GL_NO_ERROR) {
            Log::error("OpenGL error pending before debug line initialization");
            release();
            return false;
        }

        glGenVertexArrays(1, &m_VertexArray);
        glGenBuffers(1, &m_VertexBuffer);

        if (m_VertexArray == 0 || m_VertexBuffer == 0) {
            Log::error("Could not allocate debug line buffers");
            release();
            return false;
        }

        glBindVertexArray(m_VertexArray);
        glBindBuffer(GL_ARRAY_BUFFER, m_VertexBuffer);

        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, static_cast<GLsizei>(sizeof(LineVertex)), nullptr);

        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, static_cast<GLsizei>(sizeof(LineVertex)), reinterpret_cast<const void*>(offsetof(LineVertex, color)));

        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);

        if (glGetError() != GL_NO_ERROR) {
            Log::error("Debug line buffer initialization failed");
            release();
            return false;
        }

        m_Initialized = true;

        return true;
    }

    void DebugLineRenderer::shutdown() noexcept {
        release();
    }

    void DebugLineRenderer::release() noexcept {
        if (m_VertexBuffer != 0) {
            glDeleteBuffers(1, &m_VertexBuffer);
            m_VertexBuffer = 0;
        }

        if (m_VertexArray != 0) {
            glDeleteVertexArrays(1, &m_VertexArray);
            m_VertexArray = 0;
        }

        m_Shader = ShaderProgram{};

        std::vector<LineVertex>{}.swap(m_Vertices);

        m_Initialized = false;
    }

    void DebugLineRenderer::clear() noexcept {
        m_Vertices.clear();
    }

    bool DebugLineRenderer::canAppendVertices(std::size_t count) const noexcept {
        const auto maxVertices = static_cast<std::size_t>(std::numeric_limits<GLsizei>::max());

        return count <= maxVertices && m_Vertices.size() <= maxVertices - count;
    }

    bool DebugLineRenderer::addLine(const glm::vec3& from, const glm::vec3& to, const glm::vec3& color) {
        if (!m_Initialized) {
            return false;
        }

        if (!isFinitePoint(from) || !isFinitePoint(to) || !isValidColor(color)) {
            return false;
        }

        if (!canAppendVertices(2)) {
            Log::error("Too many debug line vertices");
            return false;
        }

        m_Vertices.push_back({ from, color });
        m_Vertices.push_back({ to, color });

        return true;
    }

    bool DebugLineRenderer::addBox(const AABB& bounds, const glm::vec3& color) {
        if (!m_Initialized || !bounds.isValid() || !isValidColor(color)) {
            return false;
        }

        if (!canAppendVertices(24)) {
            Log::error("Too many debug line vertices");
            return false;
        }

        const glm::vec3 corners[8] = {
            { bounds.minimum.x, bounds.minimum.y, bounds.minimum.z },
            { bounds.maximum.x, bounds.minimum.y, bounds.minimum.z },
            { bounds.maximum.x, bounds.maximum.y, bounds.minimum.z },
            { bounds.minimum.x, bounds.maximum.y, bounds.minimum.z },
            { bounds.minimum.x, bounds.minimum.y, bounds.maximum.z },
            { bounds.maximum.x, bounds.minimum.y, bounds.maximum.z },
            { bounds.maximum.x, bounds.maximum.y, bounds.maximum.z },
            { bounds.minimum.x, bounds.maximum.y, bounds.maximum.z }
        };

        constexpr unsigned int edges[12][2] = {
            { 0, 1 },{ 1, 2 },{ 2, 3 },{ 3, 0 },
            { 4, 5 },{ 5, 6 },{ 6, 7 },{ 7, 4 },
            { 0, 4 },{ 1, 5 },{ 2, 6 },{ 3, 7 }
        };

        for (const auto& edge : edges) {
            m_Vertices.push_back({ corners[edge[0]], color });
            m_Vertices.push_back({ corners[edge[1]], color });
        }

        return true;
    }

    void DebugLineRenderer::draw(const glm::mat4& viewProjection) {
        assert(m_Initialized);

        if (!m_Initialized || m_Vertices.empty()) {
            return;
        }

        const auto vertexCount = static_cast<GLsizei>(m_Vertices.size());
        const auto vertexBytes = static_cast<GLsizeiptr>(m_Vertices.size() * sizeof(LineVertex));

        m_Shader.activate();
        m_Shader.write("uViewProjection", viewProjection);

        glBindVertexArray(m_VertexArray);
        glBindBuffer(GL_ARRAY_BUFFER, m_VertexBuffer);

        glBufferData(GL_ARRAY_BUFFER, vertexBytes, m_Vertices.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_LINES, 0, vertexCount);

        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);

        ShaderProgram::deactivate();
    }

}