#include "mage/gfx/Mesh.h"
#include "mage/core/Log.h"
#include <mage/core/Vertex.h>
#include <iostream>

namespace mage {
	Mesh::Mesh(const float* vertices, std::size_t floatCount) {
		// position (3) + normal (3) + uv (2)
		constexpr std::size_t floatsPerVertex = 8;

		constexpr GLsizei stride = floatsPerVertex * sizeof(float);

		// validate the supplied vertex data
		if (!vertices || floatCount == 0 || floatCount % floatsPerVertex != 0) {
			mage::Log::error("invalid mesh vertex data\n");
			return;
		}

		m_VertexCount = static_cast<GLsizei>(floatCount / floatsPerVertex);

		glGenVertexArrays(1, &m_VAO);
		glGenBuffers(1, &m_VBO);

		if (m_VAO == 0 || m_VBO == 0) {
			mage::Log::error("failed to create mesh buffers\n");
			return;
		}

		glBindVertexArray(m_VAO);
		glBindBuffer(GL_ARRAY_BUFFER, m_VBO);

		glBufferData(GL_ARRAY_BUFFER, floatCount * sizeof(float), vertices, GL_STATIC_DRAW);

		// position atribute
		glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, nullptr);

		glEnableVertexAttribArray(0);

		// normal attribute
		glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(3 * sizeof(float)));

		glEnableVertexAttribArray(1);

		// texture coordinate attribute
		glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(6 * sizeof(float)));

		glEnableVertexAttribArray(2);

		glBindVertexArray(0);
		glBindBuffer(GL_ARRAY_BUFFER, 0);
	}

	Mesh::~Mesh() {
		if (m_VAO != 0) {
			glDeleteVertexArrays(1, &m_VAO);
		}

		if (m_VBO != 0) {
			glDeleteBuffers(1, &m_VBO);
		}
	}

	void Mesh::draw() const {
		glBindVertexArray(m_VAO);

		glDrawArrays(GL_TRIANGLES, 0, m_VertexCount);
	}

	bool Mesh::isValid() const {
		return m_VAO != 0 && m_VBO != 0 && m_VertexCount > 0;
	}
}
