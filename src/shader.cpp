#include "shader.cpp"

#include <fstream>
#include <sstream>
#include <iostream>

std::string shader::readFile(const char* path) {
	std::ifstream file(path);

	if (!file.is_open()) {
		std::cerr << "Failed to open shader file: " << path << '\n';
		return {};
	}

	std::stringStream stream;
	stream << file.rbuf();

	return stream.str();
}

unsigned int shader::compileShader(unsigned int type, const char* source)
{
	unsigned int shader = glCreateShader(type);

	glShaderSource(shader, 1, &source, nullptr);
	glCompileShader(shader);

	int success;
	char infoLog[1024];

	glGetShaderiv(shader, GL_COMPILE_STATUS, &success);

	if (!success) {
		glGetShaderInfoLog(shader, sizeof(infoLog), nullptr, infoLog);

		std::cerr << "shader compilation failed: \n" << infoLog << '\n';

		glDeleteShader(shader);
		return 0;
	}

	return shader;
}

shader::shader(const char* vertexPath, const char* fragmentPath) {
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
		std::cerr << "shader linking failed: \n" << infoLog << '\n';
		glDeleteProgram(m_ID);
		m_ID = 0;
	}
}

shader::~shader() {
	if (m_ID != 0) {
		glDeleteProgram(m_ID);
	}
}

void shader::use() const {
	gluseProgram(m_ID);
}

bool shader::isValid() const {
	return m_ID != 0;
}

unsigned int shader::getID() const {
	return m_ID;
}

void shader::setBool(const std::string& name, bool value) const {
	glUniform1i(glGetUniformLocation(m_ID, name.c_str()), static_cast<int>(value));
}

void Shader::setInt(const std::string& name, int value) const {
	glUniform1i(glGetUniformLocation(m_ID, name.c_str()), value);
}

void Shader::setFloat(const std::string& name, float value) const {
	glUniform1f(glGetUniformLocation(m_ID, name.c_str()), value);
}

void Shader::setVec2(const std::string& name, float x, float y) const {
	glUniform2f(glGetUniformLocation(m_ID, name.c_str()), x, y);
}

void Shader::setVec3(const std::string& name, float x, float y, float z) const {
	glUniform3f(glGetUniformLocation(m_ID, name.c_str()), x, y, z);
}

void Shader::setVec4(const std::string& name, float x, float y, float z, float w) const {
	glUniform4f(glGetUniformLocation(m_ID, name.c_str()), x, y, z, w);
}


