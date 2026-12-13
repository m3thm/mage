#include <mage/gfx/DebugOutput.h>
#include <mage/core/Log.h>
#include <glad/glad.h>

namespace mage::gfx {

	/*
	Parameter	Meaning

	source		Origin of the message, such as the API or shader compiler
	type		Error, performance warning or another diagnostic category
	id			Implementation-defined message identifier
	severity	Importance of the message
	length		Length of the message
	message		Human-readable diagnostic text
	userParam	Optional application data supplied when registering the callback

	APIENTRY ensures that our callback uses the calling convention expected by OpenGL, particularly on Windows.
	The static keyword here gives the function internal linkage. Other translation units don't need to know it exists.
	The severity classification is deliberately simple. We can add more detailed classifications if they become useful.
	*/

	static void APIENTRY debugCallback(GLenum source, GLenum type, GLuint id, GLenum severity, GLsizei /*length*/, const GLchar* message, const void* /*userParam*/) {
		if (type == GL_DEBUG_TYPE_ERROR || severity == GL_DEBUG_SEVERITY_HIGH) {
			Log::error("OpenGL [", id, "]: ", message);
		}
		else if (severity == GL_DEBUG_SEVERITY_MEDIUM || severity == GL_DEBUG_SEVERITY_LOW) {
			Log::warn("OpenGL [", id, "]: ", message);
		}
		else {
			Log::info("OpenGL [", id, "]: ", message);
		}

		// these can be inspected using the debugger
		(void)source;
	}

	bool enableDebugOutput() {
		if (!GLAD_GL_KHR_debug || !glDebugMessageCallback || !glDebugMessageControl) {
			Log::warn("KHR_debug is unavailable");
			return false;
		}

		GLint flags = 0;
		glGetIntegerv(GL_CONTEXT_FLAGS, &flags);

		if (!(flags & GL_CONTEXT_FLAG_DEBUG_BIT)) {
			Log::warn("OpenGL debug context was not obtained");
			return false;
		}

		glEnable(GL_DEBUG_OUTPUT);
		glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);

		glDebugMessageCallback(debugCallback, nullptr);

		glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DONT_CARE, 0, nullptr, GL_TRUE);
		glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DEBUG_SEVERITY_NOTIFICATION, 0, nullptr, GL_FALSE);

		Log::info("OpenGL debug output enabled");

		return true;
	}
	void checkErrors(const char* location) {
#ifndef NDEBUG

		GLenum error;

		while ((error = glGetError()) != GL_NO_ERROR) {
			const char* name = "GL_UNKNOWN_ERROR";

			switch (error) {
			case GL_INVALID_ENUM:
				name = "GL_INVALID_ENUM";
				break;

			case GL_INVALID_VALUE:
				name = "GL_INVALID_VALUE";
				break;

			case GL_INVALID_OPERATION:
				name = "GL_INVALID_OPERATION";
				break;

			case GL_INVALID_FRAMEBUFFER_OPERATION:
				name = "GL_INVALID_FRAMEBUFFER_OPERATION";
				break;

			case GL_OUT_OF_MEMORY:
				name = "GL_OUT_OF_MEMORY";
				break;
			}

			Log::error("OpenGL: ", name, " at ", location);
		}

#else

		(void)location;

#endif
	}
}