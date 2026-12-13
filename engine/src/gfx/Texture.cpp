#include "mage/gfx/Texture.h"
#include "mage/core/Log.h"
#include <stb_image.h>
#include <iostream>

namespace mage {
	Texture::Texture(const char* path) {
		// preserve our existing UV convention
		stbi_set_flip_vertically_on_load(true);

		int width, height, nrChannels;

		unsigned char* data = stbi_load(path, &width, &height, &nrChannels, STBI_rgb_alpha);

		if (!data) {
			mage::Log::error("failed to load texture: ", path, '\n');
			return;
		}

		glGenTextures(1, &m_ID);
		glBindTexture(GL_TEXTURE_2D, m_ID);

		// texture wrapping
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

		// texture filtering
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

		// upload decoded RGBA image data
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);

		glGenerateMipmap(GL_TEXTURE_2D);
		stbi_image_free(data);
		glBindTexture(GL_TEXTURE_2D, 0);
	}

	Texture::~Texture() {
		if (m_ID != 0) {
			glDeleteTextures(1, &m_ID);
		}
	}

	void Texture::bind(unsigned int unit) const {
		glActiveTexture(GL_TEXTURE0 + unit);
		glBindTexture(GL_TEXTURE_2D, m_ID);
	}

	bool Texture::isValid() const {
		return m_ID != 0;
	}

	unsigned int Texture::getID() const {
		return m_ID;
	}
}
