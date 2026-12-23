#pragma once

#include <mage/core/AABB.h>
#include <mage/gfx/ShaderProgram.h>

#include <glm/glm.hpp>

#include <cstddef>
#include <vector>

namespace mage::gfx {

    class DebugLineRenderer {
    public:
        DebugLineRenderer() = default;
        ~DebugLineRenderer();

        DebugLineRenderer(const DebugLineRenderer&) = delete;
        DebugLineRenderer& operator=(const DebugLineRenderer&) = delete;

        DebugLineRenderer(DebugLineRenderer&&) = delete;
        DebugLineRenderer& operator=(DebugLineRenderer&&) = delete;

        bool init();
        void shutdown() noexcept;

        void clear() noexcept;

        bool addLine(const glm::vec3& from, const glm::vec3& to, const glm::vec3& color);
        bool addBox(const AABB& bounds, const glm::vec3& color);

        bool isEmpty() const noexcept {
            return m_Vertices.empty();
        }

        void draw(const glm::mat4& viewProjection);

    private:
        struct LineVertex {
            glm::vec3 position{ 0.0f };
            glm::vec3 color{ 0.0f };
        };

        ShaderProgram m_Shader;
        unsigned int m_VertexArray = 0;
        unsigned int m_VertexBuffer = 0;

        std::vector<LineVertex> m_Vertices;

        bool m_Initialized = false;

        bool canAppendVertices(std::size_t count) const noexcept;
        void release() noexcept;
    };

}