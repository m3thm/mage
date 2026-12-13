#pragma once

#include <glad/glad.h>
#include <cstddef>

namespace mage {
	class Mesh {
	public:
		// Vertex layout: position (3), normal (3), UV (2).
		// vertices		Pointer to the CPU-side vertex data
		// floatCount	Total number of floats in the vertex array
		Mesh(const float* vertices, std::size_t floatCount);
		~Mesh();

		// prevent duplication of gpu resource ownership.
		Mesh(const Mesh&) = delete;
		Mesh& operator=(const Mesh&) = delete;

		void draw() const;
		bool isValid() const;

	private:
		unsigned int m_VAO = 0;
		unsigned int m_VBO = 0;


		GLsizei m_VertexCount = 0;
	};
}