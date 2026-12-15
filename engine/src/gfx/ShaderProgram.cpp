#include <mage/gfx/ShaderProgram.h>
#include <mage/core/Log.h>

#include <glad/glad.h>
#include <glm/gtc/type_ptr.hpp>

#include <fstream>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>
#include <cassert>

namespace mage {
    namespace {

        enum class BuildKind {
            Stage,
            Program
        };

        struct BuildObject {
            GLuint name;
            BuildKind kind;

            BuildObject(GLuint objectName, BuildKind objectKind) : name(objectName), kind(objectKind) {}

            BuildObject(const BuildObject&) = delete;
            BuildObject& operator=(const BuildObject&) = delete;

            ~BuildObject() {
                if (name == 0) {
                    return;
                }

                if (kind == BuildKind::Stage) {
                    glDeleteShader(name);
                }
                else {
                    glDeleteProgram(name);
                }
            }

            GLuint relinquish() noexcept {
                return std::exchange(name, 0u);
            }
        };

        std::string readSourceFile(const std::filesystem::path& path) {
            std::ifstream file(path, std::ios::binary | std::ios::ate);

            if (!file) {
                throw std::runtime_error("Cannot open shader source: " + path.u8string());
            }

            const std::streamoff length = file.tellg();

            if (length <= 0 ||
                length > std::numeric_limits<GLint>::max() ||
                length > std::numeric_limits<std::streamsize>::max()) {
                throw std::runtime_error(
                    "Invalid shader source size: " + path.u8string()
                );
            }

            std::string source(static_cast<std::size_t>(length), '\0');

            file.seekg(0, std::ios::beg);

            if (!file.read(source.data(), static_cast<std::streamsize>(length))) {
                throw std::runtime_error("Cannot read shader source : " + path.u8string());
            }

            return source;
        }

        void reportBuildLog(const BuildObject& object,
            const char* description) {
            GLint length = 0;

            if (object.kind == BuildKind::Stage) {
                glGetShaderiv(object.name, GL_INFO_LOG_LENGTH, &length);
            }
            else {
                glGetProgramiv(object.name, GL_INFO_LOG_LENGTH, &length);
            }

            if (length <= 1) {
                Log::error(description, ": no diagnostic available");
                return;
            }

            std::vector<char> message(static_cast<std::size_t>(length));

            if (object.kind == BuildKind::Stage) {
                glGetShaderInfoLog(object.name, length, nullptr, message.data());
            }
            else {
                glGetProgramInfoLog(object.name, length, nullptr, message.data());
            }

            Log::error(description, ": ", message.data());
        }

        bool compileStage(const BuildObject& stage, std::string_view source, const char* description) {
            if (stage.name == 0) {
                Log::error("Cannot create ", description);
                return false;
            }

            if (source.empty() || source.size() > static_cast< std::size_t>(std::numeric_limits<GLint>::max())) {
                Log::error("Invalid source for ", description);
                return false;
            }

            const GLchar* text = source.data();

            const GLint length = static_cast<GLint>(source.size());

            glShaderSource(stage.name, 1, &text, &length);
            glCompileShader(stage.name);

            GLint status = GL_FALSE;

            glGetShaderiv(stage.name, GL_COMPILE_STATUS, &status);

            if (status != GL_TRUE) {
                reportBuildLog(stage, description);
                return false;
            }

            return true;
        }
    }

    ShaderProgram ShaderProgram::fromFiles(const std::filesystem::path& vertexFile, const std::filesystem::path& fragmentFile) {
        const auto vertexText = readSourceFile(vertexFile);
        const auto fragmentText = readSourceFile(fragmentFile);

        auto program = fromSources( vertexText, fragmentText );

        if (!program.isValid()) {
            Log::error("Shader program creation failed: ", vertexFile.u8string(), " + ", fragmentFile.u8string());
        }

        return program;
    }

    ShaderProgram ShaderProgram::fromSources(std::string_view vertexSource, std::string_view fragmentSource) {
        BuildObject vertex{ glCreateShader(GL_VERTEX_SHADER), BuildKind::Stage };

        if (!compileStage(vertex, vertexSource, "Vertex compilation")) {
            return {};
        }

        BuildObject fragment{ glCreateShader(GL_FRAGMENT_SHADER), BuildKind::Stage };

        if (!compileStage(fragment, fragmentSource, "Fragment compilation")) {
            return {};
        }

        BuildObject candidate{ glCreateProgram(), BuildKind::Program };

        if (candidate.name == 0) {
            Log::error("Cannot allocate shader program");
            return {};
        }

        glAttachShader(candidate.name, vertex.name);
        glAttachShader(candidate.name, fragment.name);

        glLinkProgram(candidate.name);

        GLint status = GL_FALSE;

        glGetProgramiv(candidate.name, GL_LINK_STATUS, &status);

        if (status != GL_TRUE) {
            reportBuildLog(candidate, "Program linking");
            return {};
        }

        glDetachShader(candidate.name, vertex.name);
        glDetachShader(candidate.name, fragment.name);

        ShaderProgram result;

        result.m_Locations = std::make_unique<UniformCache>();

        result.m_Program = candidate.relinquish();

        return result;
    }

    void ShaderProgram::release() noexcept {
        if (m_Program != 0) {
            glDeleteProgram(m_Program);
            m_Program = 0;
        }

        m_Locations.reset();
    }

    ShaderProgram::~ShaderProgram() {
        release();
    }

    ShaderProgram::ShaderProgram(ShaderProgram&& other) noexcept
        : m_Program(std::exchange(other.m_Program, 0u)),
        m_Locations(std::move(other.m_Locations)) {}

    ShaderProgram& ShaderProgram::operator=(ShaderProgram&& other) noexcept {
        if (this != &other) {
            release();
            m_Program = std::exchange(other.m_Program, 0u);
            m_Locations = std::move(other.m_Locations);
        }

        return *this;
    }

    bool ShaderProgram::isValid() const {
        return m_Program != 0;
    }

    void ShaderProgram::activate() const {
        assert(isValid());

        if (isValid()) {
            glUseProgram(m_Program);
        }
    }

    int ShaderProgram::findLocation(const std::string& name) const {
        if (!isValid()) {
            return -1;
        }

#ifndef NDEBUG
        GLint currentProgram = 0;

        glGetIntegerv(GL_CURRENT_PROGRAM, &currentProgram);

        assert(static_cast<unsigned int>(currentProgram) == m_Program);
#endif

        const auto existing = m_Locations->find(name);

        if (existing != m_Locations->end()) {
            return existing->second;
        }

        const int location = glGetUniformLocation(m_Program, name.c_str());

        m_Locations->emplace(name, location);

#ifndef NDEBUG
        if (location == -1) {
            Log::warn("Inactive or unknown uniform: ", name);
        }
#endif

        return location;
    }

    void ShaderProgram::write(const std::string& name, int value) const {
        const int location = findLocation(name);

        if (location >= 0) {
            glUniform1i(location, value);
        }
    }

    void ShaderProgram::write(const std::string& name, float value) const {
        const int location = findLocation(name);

        if (location >= 0) {
            glUniform1f(location, value);
        }
    }

    void ShaderProgram::write(const std::string& name, const glm::vec3& value) const {
        const int location = findLocation(name);

        if (location >= 0) {
            glUniform3fv(location, 1, glm::value_ptr(value));
        }
    }

    void ShaderProgram::write(const std::string& name, const glm::mat3& value) const {
        const int location = findLocation(name);

        if (location >= 0) {
            glUniformMatrix3fv(location, 1, GL_FALSE, glm::value_ptr(value));
        }
    }

    void ShaderProgram::write(const std::string& name, const glm::mat4& value) const {
        const int location = findLocation(name);

        if (location >= 0) {
            glUniformMatrix4fv(location, 1, GL_FALSE, glm::value_ptr(value));
        }
    }
}