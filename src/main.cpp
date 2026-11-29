#include <glad/glad.h> // always include glad before glfw.
#include <GLFW/glfw3.h>
#include <iostream>

// update the viewport when the window is resized.
void framebufferSizeCallback(GLFWwindow* window, int width, int height) {
	glViewport(0, 0, width, height);
}

// handle keyboard input
void processInput(GLFWwindow* window) {
	if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
		glfwSetWindowShouldClose(window, true);
	}
}

int main() {
	// initialize GLFW and request an OpenGL 3.3 core context.
	glfwInit();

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

	// define the viewport. 
	// viewport is the pixel region where opengl maps rendered geometry.
	glViewport(0, 0, 800, 600); 

	// register the callback function for updating the viewport when resized.
	glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);

	// Print OpenGL version
	std::cout << "OpenGL version: " << glGetString(GL_VERSION) << '\n';

	// enable v-sync
	glfwSwapInterval(1);

	// the render loop.
	while (!glfwWindowShouldClose(window)) {
		// Input
		processInput(window);
		
		// rendering commands go here 
		glClearColor(0.29f, 0.28f, 0.69f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT);

		glfwSwapBuffers(window);
		glfwPollEvents();
	}

	// 6. Cleanup
	glfwDestroyWindow(window);
	glfwTerminate();

	return 0;
}