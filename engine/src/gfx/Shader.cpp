#include "mage/gfx/Shader.h"
#include "mage/core/Log.h"
#include <glm/gtc/type_ptr.hpp>
#include <fstream>
#include <sstream>
#include <iostream>

namespace mage {
	std::string Shader::readFile(const std::filesystem::path& path) {
		std::ifstream file(path);

		if (!file.is_open()) {
			mage::Log::error("Failed to open shader file: ", path.u8string(), '\n');
			return {};
		}

		std::stringstream stream;
		stream << file.rdbuf();

		return stream.str();
	}

	unsigned int Shader::compileShader(unsigned int type, const char* source)
	{
		unsigned int shader = glCreateShader(type);

		glShaderSource(shader, 1, &source, nullptr);
		glCompileShader(shader);

		int success;
		char infoLog[1024];

		glGetShaderiv(shader, GL_COMPILE_STATUS, &success);

		if (!success) {
			glGetShaderInfoLog(shader, sizeof(infoLog), nullptr, infoLog);

			mage::Log::error("shader compilation failed: \n", infoLog, '\n');

			glDeleteShader(shader);
			return 0;
		}

		return shader;
	}

	GLint Shader::getUniformLocation(const std::string& name) const
	{
		const auto it = m_UniformLocationCache.find(name);

		if (it != m_UniformLocationCache.end()) {
			return it->second;
		}

		const GLint location = glGetUniformLocation(m_ID, name.c_str());

		// Cache the result, even if the location is -1.
		m_UniformLocationCache.emplace(name, location);

#ifndef NDEBUG
		if (location == -1) {
			mage::Log::error("Warning: uniform '", name, " not found or inactive in program ", m_ID, '\n');
		}
#endif

		return location;
	}

	Shader::Shader(const std::filesystem::path& vertexPath, const std::filesystem::path& fragmentPath) {
		// read shader source files
		std::string vertexCode = readFile(vertexPath);
		std::string fragmentCode = readFile(fragmentPath);

		if (vertexCode.empty() || fragmentCode.empty()) return;

		// compile individual shaders
		unsigned int vertex = compileShader(GL_VERTEX_SHADER, vertexCode.c_str());
		unsigned int fragment = compileShader(GL_FRAGMENT_SHADER, fragmentCode.c_str());

		if (!vertex || !fragment) {
			if (vertex) {
				glDeleteShader(vertex);
			}

			if (fragment) {
				glDeleteShader(fragment);
			}

			return;
		}

		// link the shader program
		m_ID = glCreateProgram();

		glAttachShader(m_ID, vertex);
		glAttachShader(m_ID, fragment);

		glLinkProgram(m_ID);

		int success;
		char infoLog[1024];

		glGetProgramiv(m_ID, GL_LINK_STATUS, &success);

		glDeleteShader(vertex);
		glDeleteShader(fragment);

		if (!success) {
			glGetProgramInfoLog(m_ID, sizeof(infoLog), nullptr, infoLog);
			mage::Log::error("shader linking failed: \n", infoLog, '\n');
			glDeleteProgram(m_ID);
			m_ID = 0;
		}
	}

	Shader::~Shader() {
		if (m_ID != 0) {
			glDeleteProgram(m_ID);
		}
	}

	void Shader::use() const {
		glUseProgram(m_ID);
	}

	bool Shader::isValid() const {
		return m_ID != 0;
	}

	unsigned int Shader::getID() const {
		return m_ID;
	}

	void Shader::setBool(const std::string& name, bool value) const {
		glUniform1i(getUniformLocation(name), static_cast<int>(value));
	}

	void Shader::setInt(const std::string& name, int value) const {
		glUniform1i(getUniformLocation(name), value);
	}

	void Shader::setFloat(const std::string& name, float value) const {
		glUniform1f(getUniformLocation(name), value);
	}

	void Shader::setVec2(const std::string& name, float x, float y) const {
		glUniform2f(getUniformLocation(name), x, y);
	}

	void Shader::setVec3(const std::string& name, float x, float y, float z) const {
		glUniform3f(getUniformLocation(name), x, y, z);
	}

	void Shader::setVec3(const std::string& name, const glm::vec3& value) const {
		glUniform3fv(getUniformLocation(name), 1, glm::value_ptr(value));
	}

	void Shader::setVec4(const std::string& name, float x, float y, float z, float w) const {
		glUniform4f(getUniformLocation(name), x, y, z, w);
	}

	void Shader::setMat3(const std::string& name, const glm::mat3& value) const {
		glUniformMatrix3fv(getUniformLocation(name), 1, GL_FALSE, glm::value_ptr(value));
	}

	void Shader::setMat4(const std::string& name, const glm::mat4& value) const {
		glUniformMatrix4fv(getUniformLocation(name), 1, GL_FALSE, glm::value_ptr(value));
	}
}
