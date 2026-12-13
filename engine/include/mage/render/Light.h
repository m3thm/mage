#pragma once

#include "mage/gfx/Shader.h"
#include <glm/glm.hpp>
#include <string>
#include <cassert>
#include <cmath>

namespace mage {
	enum class LightType : int {
		Directional = 0,
		Point = 1,
		Spot = 2
	};

	struct Light {
		glm::vec3 position{ 0.0f };
		glm::vec3 direction{ 0.0f, -1.0f, 0.0f };

		glm::vec3 ambient{ 0.0f };
		glm::vec3 diffuse{ 0.5f };
		glm::vec3 specular{ 1.0f };

		LightType type = LightType::Point;

		// Distance attenuation coefficients
		float constant = 1.0f;
		float linear = 0.22f;
		float quadratic = 0.20f;

		// Spotlight half-angles, stored in degrees
		float innerAngle = 12.5f;
		float outerAngle = 17.5f;

		// uploads every field into a GLSL struct uniform called 'name'.
		// the shader must already be in use (Shader::use()).
		void upload(const Shader& shader, const std::string& name) const {
			if (type == LightType::Directional || type == LightType::Spot) {
				const float directionLengthSquared = glm::dot(direction, direction);
				assert(std::isfinite(directionLengthSquared) && directionLengthSquared > 0.0f);
			}

			if (type == LightType::Point || type == LightType::Spot)
			{
				assert(std::isfinite(constant) && constant > 0.0f);
				assert(std::isfinite(linear) && linear >= 0.0f);
				assert(std::isfinite(quadratic) && quadratic >= 0.0f);
			}

			if (type == LightType::Spot)
			{
				assert(innerAngle >= 0.0f);
				assert(outerAngle > innerAngle);
				assert(outerAngle < 90.0f);

				assert(glm::cos(glm::radians(innerAngle)) > glm::cos(glm::radians(outerAngle)));
			}

			shader.setInt(name + ".type", static_cast<int>(type));

			shader.setVec3(name + ".position", position);
			shader.setVec3(name + ".direction", direction);

			shader.setVec3(name + ".ambient", ambient);
			shader.setVec3(name + ".diffuse", diffuse);
			shader.setVec3(name + ".specular", specular);

			shader.setFloat(name + ".constant", constant);
			shader.setFloat(name + ".linear", linear);
			shader.setFloat(name + ".quadratic", quadratic);

			shader.setFloat(name + ".cutOff", glm::cos(glm::radians(innerAngle)));

			shader.setFloat(name + ".outerCutOff", glm::cos(glm::radians(outerAngle)));
		}
	};
}