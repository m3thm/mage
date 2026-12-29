#pragma once

#include <mage/core/MeshData.h>

#include <cstddef>
#include <vector>

namespace mage {

    class GpuMesh {
    public:
        GpuMesh() = default;

        explicit GpuMesh(const MeshData& data);
        ~GpuMesh();

        GpuMesh(const GpuMesh&) = delete;
        GpuMesh& operator=(const GpuMesh&) = delete;

        GpuMesh(GpuMesh&& other) noexcept;
        GpuMesh& operator=(GpuMesh&& other) noexcept;

        bool isValid() const;
        bool skinned() const { return !m_Boxes.empty(); }
        const std::vector<AABB>& boxes() const { return m_Boxes; }

        const AABB& getBounds() const;
        const std::vector<Submesh>& getSubmeshes() const;

        void bind() const;

        // Requires this mesh's VAO to be currently bound.
        void drawBoundSubmesh(std::size_t submeshIndex) const;

        void drawSubmesh(std::size_t submeshIndex) const;

    private:
        unsigned int m_SkinBuffer = 0;
        std::vector<AABB> m_Boxes;
        unsigned int m_VertexArray = 0;
        unsigned int m_VertexBuffer = 0;
        unsigned int m_IndexBuffer = 0;

        AABB m_Bounds;
        std::vector<Submesh> m_Submeshes;

        void release() noexcept;
        void takeOwnership(GpuMesh& other) noexcept;
    };

}