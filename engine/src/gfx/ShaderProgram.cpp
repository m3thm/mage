#include <mage/gfx/ShaderProgram.h>
#include <mage/core/Log.h>

#include <glad/glad.h>
#include <glm/gtc/type_ptr.hpp>

#include <fstream>
#include <sstream>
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

        // Trusted shader assets only. Resolve quoted includes relative to the
        // containing file, with a finite nesting and expanded-size budget.
        std::string expandFile(const std::filesystem::path& path, int depth = 0) {
            if (depth > 12) {
                throw std::runtime_error("Shader include nesting exceeds limit: " + path.u8string());
            }
            std::istringstream lines(readSourceFile(path));
            std::string output;
            std::string line;
            while (std::getline(lines, line)) {
                const auto start = line.find_first_not_of(" \t");
                if (start != std::string::npos && line.compare(start, 8, "#include") == 0) {
                    const auto begin = line.find_first_not_of(" \t", start + 8);
                    const auto end = line.find_last_not_of(" \t\r");
                    if (begin == std::string::npos || end <= begin + 1 || line[begin] != '"' ||
                        line.find('"', begin + 1) != end) {
                        throw std::runtime_error("Invalid #include in " + path.u8string());
                    }
                    const auto relative = std::filesystem::u8path(line.substr(begin + 1, end - begin - 1));
                    output += expandFile(path.parent_path() / relative, depth + 1);
                } else {
                    output += line;
                    output += '\n';
                }
                if (output.size() > 4u * 1024 * 1024) {
                    throw std::runtime_error("Expanded shader too large: " + path.u8string());
                }
            }
            return output;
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

    ShaderSources ShaderSources::load(const std::filesystem::path& vertexFile,
        const std::filesystem::path& fragmentFile) {
        return { expandFile(vertexFile), expandFile(fragmentFile) };
    }

    ShaderProgram ShaderProgram::fromFiles(const std::filesystem::path& vertexFile, const std::filesystem::path& fragmentFile) {
        const auto sources = ShaderSources::load(vertexFile, fragmentFile);
        auto program = fromSources(sources.vertex, sources.fragment);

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
        result.m_ModelLocation = glGetUniformLocation(result.m_Program, "uModel");
        result.m_NormalMatrixLocation = glGetUniformLocation(result.m_Program, "uNormalMatrix");

        return result;
    }

    void ShaderProgram::release() noexcept {
        if (m_Program != 0) {
            glDeleteProgram(m_Program);
        }

        m_Program = 0;
        m_ModelLocation = -1;
        m_NormalMatrixLocation = -1;

        m_Locations.reset();
    }

    ShaderProgram::~ShaderProgram() {
        release();
    }

    ShaderProgram::ShaderProgram(ShaderProgram&& other) noexcept
        : m_Program(std::exchange(other.m_Program, 0u)),
        m_ModelLocation(std::exchange(other.m_ModelLocation, -1)),
        m_NormalMatrixLocation(std::exchange(other.m_NormalMatrixLocation, -1)),
        m_Locations(std::move(other.m_Locations)) {}

    ShaderProgram& ShaderProgram::operator=(ShaderProgram&& other) noexcept {
        if (this != &other) {
            release();
            m_Program = std::exchange(other.m_Program, 0u);
            m_Locations = std::move(other.m_Locations);
            m_ModelLocation = std::exchange(other.m_ModelLocation, -1);
            m_NormalMatrixLocation = std::exchange(other.m_NormalMatrixLocation, -1);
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

    bool ShaderProgram::hasUniformBlock(const char* blockName) const {
        if (!isValid() || !blockName) {
            return false;
        }

        const GLuint index = glGetUniformBlockIndex(m_Program, blockName);

        return index != GL_INVALID_INDEX;
    }

    bool ShaderProgram::connectUniformBlock(const char* blockName, unsigned int binding, std::size_t expectedSize) const
    {
        if (!isValid()) {
            return false;
        }

        const GLuint index = glGetUniformBlockIndex(m_Program, blockName);

        if (index == GL_INVALID_INDEX) {
            Log::error("Required uniform block missing: ", blockName);
            return false;
        }

        GLint actualSize = 0;

        glGetActiveUniformBlockiv(m_Program, index, GL_UNIFORM_BLOCK_DATA_SIZE, &actualSize);

        if (actualSize <= 0 || static_cast<std::size_t>(actualSize) != expectedSize) {

            Log::error("Uniform block layout size mismatch: ", blockName);

            return false;
        }

        glUniformBlockBinding(m_Program, index, binding);

        return glGetError() == GL_NO_ERROR;
    }

    bool ShaderProgram::hasModelMatrix() const noexcept {
        return m_ModelLocation >= 0;
    }

    bool ShaderProgram::hasNormalMatrix() const noexcept {
        return m_NormalMatrixLocation >= 0;
    }

    void ShaderProgram::writeModel(const glm::mat4& value) const {
        if (hasModelMatrix()) {
            glUniformMatrix4fv(
                m_ModelLocation,
                1,
                GL_FALSE,
                glm::value_ptr(value)
            );
        }
    }

    void ShaderProgram::writeNormalMatrix(const glm::mat3& value) const {
        if (hasNormalMatrix()) {
            glUniformMatrix3fv(
                m_NormalMatrixLocation,
                1,
                GL_FALSE,
                glm::value_ptr(value)
            );
        }
    }

    void ShaderProgram::deactivate() {
        glUseProgram(0);
    }

}