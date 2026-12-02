#include <glad/glad.h> // always include glad before glfw.
#include <GLFW/glfw3.h>
#include "Shader.h"
#include "Camera.h"
#include <stb_image.h>
#include <iostream>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <iterator>
#include <algorithm>
#include <cmath>

struct CameraInput
{
	Camera camera;

	bool firstMouse = true;

	double lastX = 0.0;
	double lastY = 0.0;
};

void mouseCallback(GLFWwindow* window, double xPos, double yPos) {
	// GLFW allows us to associate our own data with a window using a void* pointer.
	// We'll associate our CameraInput instance with the window so callbacks can access it without requiring global camera variables.
	// The static_cast<CameraInput*>() converts the generic pointer back to its original type.
	auto* input = static_cast<CameraInput*>(glfwGetWindowUserPointer(window));

	if (!input || !glfwGetWindowAttrib(window, GLFW_FOCUSED)) {
		return;
	}

	// initialize mouse coordinates on the first event
	if (input->firstMouse) {
		input->lastX = xPos;
		input->lastY = yPos;
		input->firstMouse = false;
		return;
	}

	float xOffset = static_cast<float>(xPos - input->lastX);
	// GLFW cursor Y coordinates increase downward. We want moving the mouse upward to increase the camera's pitch.
	float yOffset = static_cast<float>(input->lastY - yPos);

	input->lastX = xPos;
	input->lastY = yPos;

	input->camera.processMouseMovement(xOffset, yOffset);
}

void windowFocusCallback(GLFWwindow* window, int focused) {
	auto* input = static_cast<CameraInput*>(glfwGetWindowUserPointer(window));

	// When the window loses or regains focus, we reset our mouse reference position.
	// This helps prevent sudden camera jumps when switching between Visual Studio and mage.
	if (input) {
		input->firstMouse = true;
	}
}

void scrollCallback(GLFWwindow* window, double xOffset, double yOffset) {
	auto* input = static_cast<CameraInput*>(glfwGetWindowUserPointer(window));

	if (input && glfwGetWindowAttrib(window, GLFW_FOCUSED)) {
		input->camera.processMouseScroll(static_cast<float>(yOffset));
	}
}

// handle keyboard input
void processInput(GLFWwindow* window, Camera& camera, float deltaTime) {
	// ignore keyboard movement when unfocused
	if (!glfwGetWindowAttrib(window, GLFW_FOCUSED)) {
		return;
	}

	if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
		glfwSetWindowShouldClose(window, true);
	}

	if (glfwGetKey(window, GLFW_KEY_F1) == GLFW_PRESS) {
		glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
	}

	if (glfwGetKey(window, GLFW_KEY_F2) == GLFW_PRESS) {
		glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
	}

	float forward = 0.0f;
	float right = 0.0f;

	if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) {
		forward += 1.0f;
	}

	if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) {
		forward -= 1.0f;
	}

	if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) {
		right -= 1.0f;
	}

	if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) {
		right += 1.0f;
	}

	camera.move(forward, right, deltaTime);
}

unsigned int loadTexture(const char* path) {
	int width, height, nrChannels;

	unsigned char* data = stbi_load(path, &width, &height, &nrChannels, STBI_rgb_alpha);

	if (!data) {
		std::cerr << "failed to load texture: " << path << '\n';
		return 0;
	}

	unsigned int texture;

	// generates one texture name and stores it in our texture variable.
	// just like VAO and VBO IDs, this integer is a handle that references an OpenGL resource.
	glGenTextures(1, &texture);

	// selects the texture for operations on the GL_TEXTURE_2D target of the active texture unit.
	// subsequent configuration and upload operations affect this bound texture.
	glBindTexture(GL_TEXTURE_2D, texture);

	// texture wrapping
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	
	// texture filtering
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

	// upload image data
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);

	glGenerateMipmap(GL_TEXTURE_2D);
	stbi_image_free(data);
	glBindTexture(GL_TEXTURE_2D, 0);
	
	return texture;
}

int runRenderer(GLFWwindow* window, Camera& camera)
{
	Shader shader(
		MAGE_SHADER_DIR "/basic.vert",
		MAGE_SHADER_DIR "/basic.frag"
	);

	if (!shader.isValid())
	{
		return -1;
	}

	// Flip images to match our UV convention
	stbi_set_flip_vertically_on_load(true);

	unsigned int texture1 = loadTexture(
		MAGE_TEXTURE_DIR "/container.jpg"
	);

	if (texture1 == 0)
	{
		return -1;
	}

	unsigned int texture2 = loadTexture(
		MAGE_TEXTURE_DIR "/awesomeface.png"
	);

	if (texture2 == 0)
	{
		glDeleteTextures(1, &texture1);
		return -1;
	}


	float vertices[] = {
		// Position             // UV

		// Back face (-Z)
		-0.5f, -0.5f, -0.5f,   0.0f, 0.0f,
		-0.5f,  0.5f, -0.5f,   0.0f, 1.0f,
		 0.5f,  0.5f, -0.5f,   1.0f, 1.0f,
		 0.5f,  0.5f, -0.5f,   1.0f, 1.0f,
		 0.5f, -0.5f, -0.5f,   1.0f, 0.0f,
		-0.5f, -0.5f, -0.5f,   0.0f, 0.0f,

		// Front face (+Z)
		-0.5f, -0.5f,  0.5f,   0.0f, 0.0f,
		 0.5f, -0.5f,  0.5f,   1.0f, 0.0f,
		 0.5f,  0.5f,  0.5f,   1.0f, 1.0f,
		 0.5f,  0.5f,  0.5f,   1.0f, 1.0f,
		-0.5f,  0.5f,  0.5f,   0.0f, 1.0f,
		-0.5f, -0.5f,  0.5f,   0.0f, 0.0f,

		// Left face (-X)
		-0.5f, -0.5f, -0.5f,   0.0f, 0.0f,
		-0.5f, -0.5f,  0.5f,   1.0f, 0.0f,
		-0.5f,  0.5f,  0.5f,   1.0f, 1.0f,
		-0.5f,  0.5f,  0.5f,   1.0f, 1.0f,
		-0.5f,  0.5f, -0.5f,   0.0f, 1.0f,
		-0.5f, -0.5f, -0.5f,   0.0f, 0.0f,

		// Right face (+X)
		 0.5f, -0.5f,  0.5f,   0.0f, 0.0f,
		 0.5f, -0.5f, -0.5f,   1.0f, 0.0f,
		 0.5f,  0.5f, -0.5f,   1.0f, 1.0f,
		 0.5f,  0.5f, -0.5f,   1.0f, 1.0f,
		 0.5f,  0.5f,  0.5f,   0.0f, 1.0f,
		 0.5f, -0.5f,  0.5f,   0.0f, 0.0f,

		 // Bottom face (-Y)
		 -0.5f, -0.5f, -0.5f,   0.0f, 0.0f,
		  0.5f, -0.5f, -0.5f,   1.0f, 0.0f,
		  0.5f, -0.5f,  0.5f,   1.0f, 1.0f,
		  0.5f, -0.5f,  0.5f,   1.0f, 1.0f,
		 -0.5f, -0.5f,  0.5f,   0.0f, 1.0f,
		 -0.5f, -0.5f, -0.5f,   0.0f, 0.0f,

		 // Top face (+Y)
		 -0.5f,  0.5f,  0.5f,   0.0f, 0.0f,
		  0.5f,  0.5f,  0.5f,   1.0f, 0.0f,
		  0.5f,  0.5f, -0.5f,   1.0f, 1.0f,
		  0.5f,  0.5f, -0.5f,   1.0f, 1.0f,
		 -0.5f,  0.5f, -0.5f,   0.0f, 1.0f,
		 -0.5f,  0.5f,  0.5f,   0.0f, 0.0f
	};

	const GLsizei vertexCount = static_cast<GLsizei>(std::size(vertices) / 5);

	unsigned int VAO, VBO;

	glGenVertexArrays(1, &VAO);
	glGenBuffers(1, &VBO);

	glBindVertexArray(VAO);

	glBindBuffer(GL_ARRAY_BUFFER, VBO);

	glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

	// Position attribute
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), nullptr);

	glEnableVertexAttribArray(0);

	// Texture coordinate attribute
	glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));

	glEnableVertexAttribArray(2);

	glBindVertexArray(0);
	glBindBuffer(GL_ARRAY_BUFFER, 0);

	// Assign sampler to texture unit 0
	shader.use();
	shader.setInt("uTexture1", 0);
	shader.setInt("uTexture2", 1);

	glm::vec3 cubePositions[] = {
		glm::vec3(0.0f,  0.0f,   0.0f),
		glm::vec3(2.0f,  5.0f, -15.0f),
		glm::vec3(-1.5f, -2.2f,  -2.5f),
		glm::vec3(-3.8f, -2.0f, -12.3f),
		glm::vec3(2.4f, -0.4f,  -3.5f),
		glm::vec3(-1.7f,  3.0f,  -7.5f),
		glm::vec3(1.3f, -2.0f,  -2.5f),
		glm::vec3(1.5f,  2.0f,  -2.5f),
		glm::vec3(1.5f,  0.2f,  -1.5f),
		glm::vec3(-1.3f,  1.0f,  -1.5f)
	};

	double lastFrameTime = glfwGetTime();

	// Render loop
	while (!glfwWindowShouldClose(window))
	{
		glfwPollEvents();

		// Preserve our viewport resizing fix
		int width, height;
		glfwGetFramebufferSize(window, &width, &height);

		// minimized window check.
		if (width == 0 || height == 0)
		{
			glfwWaitEvents();
			lastFrameTime = glfwGetTime();
			continue;
		}

		// calculate elapsed time since previous frame
		double currentFrameTime = glfwGetTime();
		float deltaTime = static_cast<float>(currentFrameTime - lastFrameTime);
		lastFrameTime = currentFrameTime;

		// prevent excesively large movement after a stall
		deltaTime = std::clamp(deltaTime, 0.0f, 0.1f);

		processInput(window, camera, deltaTime);

		glViewport(0, 0, width, height);

		glClearColor(0.2f, 0.3f, 0.3f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

		// activate shader
		shader.use();

		// view matrix
		glm::mat4 view = camera.getViewMatrix();
		
		// projection matrix with a dynamic aspect ratio. using the actual framebuffer dimensions instead of hard coding.
		glm::mat4 projection = glm::perspective(glm::radians(camera.getFov()), static_cast<float>(width) / static_cast<float>(height), 0.1f, 100.0f);

		// upload matrices
		shader.setMat4("uView", view);
		shader.setMat4("uProjection", projection);

		// Bind texture to unit 0
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, texture1);

		// Bind texture to unit 1
		glActiveTexture(GL_TEXTURE1);
		glBindTexture(GL_TEXTURE_2D, texture2);

		// Bind shared geometry
		glBindVertexArray(VAO);

		// render all cubes
		for (std::size_t i = 0; i < std::size(cubePositions); ++i)
		{
			glm::mat4 model(1.0f);

			model = glm::translate(model, cubePositions[i]);

			float angle = 20.0f * static_cast<float>(i);

			model = glm::rotate(model, glm::radians(angle), glm::vec3(1.0f, 0.3f, 0.5f));

			shader.setMat4("uModel", model);

			glDrawArrays(GL_TRIANGLES, 0, vertexCount);
		}

		glfwSwapBuffers(window);
	}

	// Release GPU resources
	glDeleteVertexArrays(1, &VAO);
	glDeleteBuffers(1, &VBO);
	glDeleteTextures(1, &texture1);
	glDeleteTextures(1, &texture2);

	return 0;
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

		glfwDestroyWindow(window);
		glfwTerminate();
		return -1;
	}

	// Print OpenGL version
	std::cout << "OpenGL version: " << glGetString(GL_VERSION) << '\n';

	// Enable v-sync
	glfwSwapInterval(1);

	// Enable depth testing for 3D rendering
	glEnable(GL_DEPTH_TEST);
	
	CameraInput input;

	glfwSetWindowUserPointer(window, &input);
	glfwSetCursorPosCallback(window, mouseCallback);
	glfwSetWindowFocusCallback(window, windowFocusCallback);
	glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
	glfwSetScrollCallback(window, scrollCallback);

	int result = runRenderer(window, input.camera);

	// All renderer resources have left scope
	glfwDestroyWindow(window);
	glfwTerminate();

	return result;
}