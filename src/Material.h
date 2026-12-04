#pragma once

#include "Texture.h"
#include "Shader.h"
#include <glm/glm.hpp>
#include <string>

struct Material {
	// non-owning pointers: the Texture objects must outlive the Material
	const Texture* diffuse = nullptr;   // colour map (also drives ambient)
	const Texture* specular = nullptr;  // highlight-intensity map
	float shininess = 32.0f;

	// binds the maps to texture units 0 and 1, then points the shader's
	// sampler uniforms at those units. shader must already be in use.
	void upload(const Shader& shader, const std::string& name) const {
		// a sampler uniform holds a texture UNIT number, not a texture ID
		diffuse->bind(0);
		specular->bind(1);

		shader.setInt(name + ".diffuse", 0);
		shader.setInt(name + ".specular", 1);
		shader.setFloat(name + ".shininess", shininess);
	}
};