#pragma once

#include <cstddef>

namespace mage {

    enum class UniformUsage {
        Static,
        Dynamic
    };

    class UniformBuffer {
    public:
        UniformBuffer() = default;
        ~UniformBuffer();

        UniformBuffer(const UniformBuffer&) = delete;
        UniformBuffer& operator=(const UniformBuffer&) = delete;

        UniformBuffer(UniformBuffer&& other) noexcept;
        UniformBuffer& operator=(UniformBuffer&& other) noexcept;

        bool allocate(std::size_t bytes, UniformUsage usage, const void* initialData = nullptr);
        bool upload(const void* data, std::size_t bytes);
        void bindBase(unsigned int binding) const;

        bool isValid() const noexcept;
        void release() noexcept;

    private:
        unsigned int m_Buffer = 0;
        std::size_t m_Size = 0;
    };

}