#include "mage/gfx/Texture.h"
#include "mage/core/Log.h"
#include <stb_image.h>
#include <iostream>
#include <fstream>
#include <vector>
#include <limits>

namespace mage {
	Texture::Texture(const std::filesystem::path& path) {
		std::ifstream file(path, std::ios::binary | std::ios::ate);

		if (!file) {
			Log::error("Failed to open texture: ", path.u8string());
			return;
		}

		const std::streamoff length = file.tellg();

		if (length <= 0 || length > std::numeric_limits<int>::max()) {
			Log::error("Invalid texture file size: ", path.u8string());
			return;
		}

		std::vector<unsigned char> encodedData(static_cast<std::size_t>(length));

		file.seekg(0, std::ios::beg);

		if (!file.read(reinterpret_cast<char*>(encodedData.data()), static_cast<std::streamsize>(length))) {
			Log::error("Failed to read texture: ", path.u8string());
			return;
		}

		// preserve our existing UV convention
		stbi_set_flip_vertically_on_load(true);

		int width, height, nrChannels;
		unsigned char* data = stbi_load_from_memory(encodedData.data(), static_cast<int>(encodedData.size()), &width, &height, &nrChannels, STBI_rgb_alpha);

		if (!data) {
			Log::error("Failed to decode texture: ", path.u8string());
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
