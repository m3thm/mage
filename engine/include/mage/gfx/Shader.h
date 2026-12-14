#pragma once 

#include <glad/glad.h>
#include <string>
#include <glm/glm.hpp>
#include <unordered_map>
#include <filesystem>

namespace mage {
	class Shader {
	public:
		Shader(const std::filesystem::path& vertexPath, const std::filesystem::path& fragmentPath);

		~Shader();

		// prevent accidental duplication of GPU ownership.
		// Overloads the '=' assignment operator to take a const reference to another Shader,
		// and uses '= delete' (C++11) to tell the compiler to forbid this operation.
		Shader(const Shader&) = delete;
		Shader& operator=(const Shader&) = delete;

		void use() const;

		bool isValid() const;
		unsigned int getID() const;

		// uniform setters
		void setBool(const std::string& name, bool value) const;
		void setInt(const std::string& name, int value) const;
		void setFloat(const std::string& name, float value) const;
		void setVec2(const std::string& name, float x, float y) const;
		void setVec3(const std::string& name, float x, float y, float z) const;
		void setVec3(const std::string& name, const glm::vec3& value) const;
		void setVec4(const std::string& name, float x, float y, float z, float w) const;
		void setMat3(const std::string& name, const glm::mat3& value) const;
		void setMat4(const std::string& name, const glm::mat4& value) const;

	private:
		unsigned int m_ID = 0;

		static std::string readFile(const std::filesystem::path& path);

		static unsigned int compileShader(unsigned int type, const char* source);

		mutable std::unordered_map<std::string, GLint> m_UniformLocationCache;

		GLint getUniformLocation(const std::string& name) const;
	};
}