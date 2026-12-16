#pragma once

#include <glm/glm.hpp>

#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <memory>

namespace mage {

    class ShaderProgram {
    public:
        ShaderProgram() = default;
        ~ShaderProgram();

        ShaderProgram(const ShaderProgram&) = delete;
        ShaderProgram& operator=(const ShaderProgram&) = delete;

        ShaderProgram(ShaderProgram&& other) noexcept;
        ShaderProgram& operator=(ShaderProgram&& other) noexcept;

        static ShaderProgram fromFiles(const std::filesystem::path& vertexFile, const std::filesystem::path& fragmentFile);
        static ShaderProgram fromSources(std::string_view vertexSource, std::string_view fragmentSource);

        bool isValid() const;
        void activate() const;

        void write(const std::string& name, int value) const;
        void write(const std::string& name, float value) const;
        void write(const std::string& name, const glm::vec3& value) const;
        void write(const std::string& name, const glm::mat3& value) const;
        void write(const std::string& name, const glm::mat4& value) const;

    private:
        using UniformCache = std::unordered_map<std::string, int>;

        unsigned int m_Program = 0;

        std::unique_ptr<UniformCache> m_Locations;

        int findLocation(const std::string& name) const;
        void release() noexcept;
    };

}