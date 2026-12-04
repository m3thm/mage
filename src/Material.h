#pragma once

#include "Shader.h"
#include <glm/glm.hpp>
#include <string>

struct Material {
	glm::vec3 ambient;
	glm::vec3 diffuse;
	glm::vec3 specular;
	float shininess;

	// uploads every field into a GLSL struct uniform called 'name'.
	// the shader must already be in use (Shader::use()).
	void upload(const Shader& shader, const std::string& name) const {
		shader.setVec3(name + ".ambient", ambient);
		shader.setVec3(name + ".diffuse", diffuse);
		shader.setVec3(name + ".specular", specular);
		shader.setFloat(name + ".shininess", shininess);
	}
};