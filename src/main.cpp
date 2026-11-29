#include <glad/glad.h> // always include glad before glfw.
#include <GLFW/glfw3.h>
#include "Shader.h"
#include <iostream>

// handle keyboard input
void processInput(GLFWwindow* window) {
	if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
		glfwSetWindowShouldClose(window, true);
	}

	if (glfwGetKey(window, GLFW_KEY_F1) == GLFW_PRESS)
	{
		glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
	}

	if (glfwGetKey(window, GLFW_KEY_F2) == GLFW_PRESS)
	{
		glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
	}
}

int main() {
	// initialize GLFW and request an OpenGL 3.3 core context.
	if (!glfwInit()) {
		std::cerr << "failed to initialize GLFW\n";
		return -1;
	}

	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);

	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

	// create a window, with a resolution of 800 x 600.
	GLFWwindow* window = glfwCreateWindow(800, 600, "mage", nullptr, nullptr);

	if (!window) {
		std::cerr << "failed to create a window\n";
		glfwTerminate();
		return -1;
	}

	// selects the window's opengl context for the current thread.
	glfwMakeContextCurrent(window);

	// initialize GLAD.
	if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
		std::cerr << "failed to initialize GLAD\n";
		glfwTerminate();
		return -1;
	}

	// Print OpenGL version
	std::cout << "OpenGL version: " << glGetString(GL_VERSION) << '\n';

	// Enable v-sync
	glfwSwapInterval(1);
	
	{
		Shader shader(
			MAGE_SHADER_DIR "/basic.vert",
			MAGE_SHADER_DIR "/basic.frag"
		);

		if (!shader.isValid()) {
			glfwDestroyWindow(window);
			glfwTerminate();
			return -1;
		}

		float vertices[] = {
			// Position             // Color
			 0.5f, -0.5f, 0.0f,    1.0f, 0.0f, 0.0f,
			-0.5f, -0.5f, 0.0f,    0.0f, 1.0f, 0.0f,
			 0.0f,  0.5f, 0.0f,    0.0f, 0.0f, 1.0f
		};

		// VBO (Vertex Buffer Object) - Stores the actual vertex data in an OpenGL buffer.
		// VAO (Vertex Array Object) - Stores vertex attribute configurations and their associated buffers.
		// EBO (Element Buffer Object) - Stores indices referencing vertices, allowing us to reuse them.
		unsigned int VAO, VBO;

		glGenVertexArrays(1, &VAO); // generates a VAO Id.
		glGenBuffers(1, &VBO); // generates a buffer Id.

		glBindVertexArray(VAO); // selects the active VAO.

		glBindBuffer(GL_ARRAY_BUFFER, VBO); // selects the active buffer.

		/*
		allocates buffer storage and uploads data.
		GL_STATIC_DRAW is a usage hint. there are 3 types:
		   GL_STATIC_DRAW	Data rarely changes
		   GL_DYNAMIC_DRAW	Data changes frequently
		   GL_STREAM_DRAW	Data is used only a few times after uploading
		*/
		glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

		glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), nullptr);

		glEnableVertexAttribArray(0);

		// Color Atrribute
		glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));

		glEnableVertexAttribArray(1);

		glBindVertexArray(0);
		glBindBuffer(GL_ARRAY_BUFFER, 0);

		// the render loop.
		while (!glfwWindowShouldClose(window))
		{
			// Process events and input
			glfwPollEvents();
			processInput(window);

			// Update viewport
			int width, height;
			glfwGetFramebufferSize(window, &width, &height);

			if (width == 0 || height == 0)
			{
				glfwWaitEvents();
				continue;
			}

			glViewport(0, 0, width, height);

			// Clear framebuffer
			glClearColor(0.2f, 0.3f, 0.3f, 1.0f);
			glClear(GL_COLOR_BUFFER_BIT);

			// activate shader
			shader.use();

			float time = static_cast<float>(glfwGetTime());

			float brightness = std::sin(time) * 0.5f + 0.5f;

			shader.setFloat("uBrightness", brightness);

			// Render geometry
			glBindVertexArray(VAO);
			glDrawArrays(GL_TRIANGLES, 0, 3);

			// Present frame
			glfwSwapBuffers(window);
		}

		glDeleteVertexArrays(1, &VAO);
		glDeleteBuffers(1, &VBO);

	}

	// Cleanup
	glfwDestroyWindow(window);
	glfwTerminate();

	return 0;
}