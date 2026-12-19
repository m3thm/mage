#include <mage/gfx/DebugOutput.h>
#include <mage/core/Log.h>
#include <glad/glad.h>
#include <array>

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

		constexpr std::array<GLenum, 3> reportedSeverities{ GL_DEBUG_SEVERITY_HIGH, GL_DEBUG_SEVERITY_MEDIUM, GL_DEBUG_SEVERITY_LOW };

		glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DONT_CARE, 0, nullptr, GL_FALSE);

		for (GLenum severity : reportedSeverities) {
			glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, severity, 0, nullptr, GL_TRUE);
		}

		glDebugMessageCallback(debugCallback, nullptr);

		glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
		glEnable(GL_DEBUG_OUTPUT);

		Log::info("OpenGL debug output enabled");

		return true;
	}

#ifndef NDEBUG

	namespace {

		struct ErrorDescription {
			GLenum code;
			const char* description;
		};

		constexpr std::array<ErrorDescription, 5>
			errorDescriptions{ {
				{
					GL_INVALID_ENUM,
					"Unsupported enumeration value"
				},
				{
					GL_INVALID_VALUE,
					"Parameter outside its valid range"
				},
				{
					GL_INVALID_OPERATION,
					"Operation incompatible with current GL state"
				},
				{
					GL_INVALID_FRAMEBUFFER_OPERATION,
					"Framebuffer is incomplete"
				},
				{
					GL_OUT_OF_MEMORY,
					"Graphics memory allocation failed"
				}
			} };

		const char* describeError(GLenum code) noexcept {
			for (const auto& entry : errorDescriptions) {
				if (entry.code == code) {
					return entry.description;
				}
			}

			return "Unclassified OpenGL error";
		}

	}

#endif

	void checkErrors(const char* location) {
#ifndef NDEBUG

		for (GLenum pending = glGetError();
			pending != GL_NO_ERROR;
			pending = glGetError()) {

			Log::error("OpenGL error ", static_cast<unsigned int>(pending), ": ", describeError(pending), " at ", location);
		}

#else

		(void)location;

#endif
	}
}