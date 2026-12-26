#pragma once

#include <glm/glm.hpp>

#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <memory>
#include <cstddef>

namespace mage {

    struct ShaderSources {
        std::string vertex;
        std::string fragment;

        static ShaderSources load(const std::filesystem::path& vertexFile,
            const std::filesystem::path& fragmentFile);
    };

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

        bool hasUniformBlock(const char* blockName) const;
        bool connectUniformBlock(const char* blockName, unsigned int binding, std::size_t expectedSize) const;
        bool hasModelMatrix() const noexcept;
        bool hasNormalMatrix() const noexcept;

        void writeModel(const glm::mat4& value) const;
        void writeNormalMatrix(const glm::mat3& value) const;

        static void deactivate();

    private:
        using UniformCache = std::unordered_map<std::string, int>;

        unsigned int m_Program = 0;
        int m_ModelLocation = -1;
        int m_NormalMatrixLocation = -1;

        std::unique_ptr<UniformCache> m_Locations;

        int findLocation(const std::string& name) const;
        void release() noexcept;
    };

}