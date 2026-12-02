#pragma once 

#include <glad/glad.h>

class Texture {
public:
	explicit Texture(const char* patch);

	~Texture();

	// prevent duplication of GPU resource ownership
	Texture(const Texture&) = delete;
	Texture& operator=(const Texture&) = delete;

	void bind(unsigned int unit = 0) const;
	bool isValid() const;
	unsigned int getID() const;

private:
	unsigned int m_ID = 0;
};