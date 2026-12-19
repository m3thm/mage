#include <mage/gfx/UniformBuffer.h>
#include <mage/core/Log.h>

#include <glad/glad.h>

#include <utility>
#include <cassert>

namespace mage {
    bool UniformBuffer::allocate(std::size_t bytes, UniformUsage usage, const void* initialData) {
        if (isValid() || bytes == 0) {
            return false;
        }

        if (glGetError() != GL_NO_ERROR) {
            Log::error("Pending GL error before UBO allocation");
            return false;
        }

        GLint limit = 0;
        glGetIntegerv(GL_MAX_UNIFORM_BLOCK_SIZE, &limit);

        if (limit <= 0 || bytes > static_cast<std::size_t>(limit)) {
            return false;
        }

        glGenBuffers(1, &m_Buffer);

        if (m_Buffer == 0) {
            return false;
        }

        const GLenum hint = usage == UniformUsage::Dynamic ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW;

        glBindBuffer(GL_UNIFORM_BUFFER, m_Buffer);

        glBufferData(GL_UNIFORM_BUFFER, static_cast<GLsizeiptr>(bytes), initialData, hint);

        glBindBuffer(GL_UNIFORM_BUFFER, 0);

        if (glGetError() != GL_NO_ERROR) {
            release();
            return false;
        }

        m_Size = bytes;
        return true;
    }

    bool UniformBuffer::upload(const void* data, std::size_t bytes) {
        if (!isValid() || !data || bytes != m_Size) {
            return false;
        }

        if (glGetError() != GL_NO_ERROR) {
            Log::error("Pending GL error before UBO upload");
            return false;
        }

        glBindBuffer(GL_UNIFORM_BUFFER, m_Buffer);

        glBufferSubData(GL_UNIFORM_BUFFER, 0, static_cast<GLsizeiptr>(bytes), data);

        glBindBuffer(GL_UNIFORM_BUFFER, 0);

        return glGetError() == GL_NO_ERROR;
    }

    void UniformBuffer::bindBase(unsigned int binding) const {
        assert(isValid());

        if (isValid()) {
            glBindBufferBase(GL_UNIFORM_BUFFER, binding, m_Buffer);
        }
    }

    bool UniformBuffer::isValid() const noexcept {
        return m_Buffer != 0;
    }

    UniformBuffer::~UniformBuffer() {
        release();
    }

    void UniformBuffer::release() noexcept {
        if (m_Buffer != 0) {
            glDeleteBuffers(1, &m_Buffer);
        }

        m_Buffer = 0;
        m_Size = 0;
    }

    UniformBuffer::UniformBuffer(UniformBuffer&& other) noexcept
        : m_Buffer(std::exchange(other.m_Buffer, 0u)),
        m_Size(std::exchange(other.m_Size, std::size_t{ 0 })) {}

    UniformBuffer& UniformBuffer::operator=(UniformBuffer&& other) noexcept {
        if (this != &other) {
            release();

            m_Buffer = std::exchange(other.m_Buffer, 0u);
            m_Size = std::exchange(other.m_Size, std::size_t{ 0 });
        }

        return *this;
    }
}