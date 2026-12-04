#include <glad/glad.h> // always include glad before glfw.
#include <GLFW/glfw3.h>
#include "Shader.h"
#include "Camera.h"
#include "Mesh.h"
#include "Material.h"
#include "Light.h"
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

// We don't currently use focused, but it is required by GLFW's callback signature.
// It is possible to omit it's name to avoid  unused parameter warnings, but I will leave them be for clarity.
void windowFocusCallback(GLFWwindow* window, int focused) {
	auto* input = static_cast<CameraInput*>(glfwGetWindowUserPointer(window));

	// When the window loses or regains focus, we reset our mouse reference position.
	// This helps prevent sudden camera jumps when switching between Visual Studio and mage.
	if (input) {
		input->firstMouse = true;
	}
}

// We don't currently use xOffset, but it is required by GLFW's callback signature.
// It is possible to omit it's name to avoid  unused parameter warnings, but I will leave them be for clarity.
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

int runRenderer(GLFWwindow* window, Camera& camera)
{
	Shader lightingShader(MAGE_SHADER_DIR "/lighting.vert", MAGE_SHADER_DIR "/lighting.frag");

	if (!lightingShader.isValid()) {
		return -1;
	}

	Shader lampShader(MAGE_SHADER_DIR "/lamp.vert", MAGE_SHADER_DIR "/lamp.frag");

	if (!lampShader.isValid()) {
		return -1;
	}


	float vertices[] = {
		// Position              // Normal             // UV

		// Back face (-Z)
		-0.5f, -0.5f, -0.5f,    0.0f, 0.0f,-1.0f,   0.0f, 0.0f,
		-0.5f,  0.5f, -0.5f,    0.0f, 0.0f,-1.0f,   0.0f, 1.0f,
		 0.5f,  0.5f, -0.5f,    0.0f, 0.0f,-1.0f,   1.0f, 1.0f,
		 0.5f,  0.5f, -0.5f,    0.0f, 0.0f,-1.0f,   1.0f, 1.0f,
		 0.5f, -0.5f, -0.5f,    0.0f, 0.0f,-1.0f,   1.0f, 0.0f,
		-0.5f, -0.5f, -0.5f,    0.0f, 0.0f,-1.0f,   0.0f, 0.0f,

		// Front face (+Z)
		-0.5f, -0.5f,  0.5f,    0.0f, 0.0f, 1.0f,   0.0f, 0.0f,
		 0.5f, -0.5f,  0.5f,    0.0f, 0.0f, 1.0f,   1.0f, 0.0f,
		 0.5f,  0.5f,  0.5f,    0.0f, 0.0f, 1.0f,   1.0f, 1.0f,
		 0.5f,  0.5f,  0.5f,    0.0f, 0.0f, 1.0f,   1.0f, 1.0f,
		-0.5f,  0.5f,  0.5f,    0.0f, 0.0f, 1.0f,   0.0f, 1.0f,
		-0.5f, -0.5f,  0.5f,    0.0f, 0.0f, 1.0f,   0.0f, 0.0f,

		// Left face (-X)
		-0.5f, -0.5f, -0.5f,   -1.0f, 0.0f, 0.0f,   0.0f, 0.0f,
		-0.5f, -0.5f,  0.5f,   -1.0f, 0.0f, 0.0f,   1.0f, 0.0f,
		-0.5f,  0.5f,  0.5f,   -1.0f, 0.0f, 0.0f,   1.0f, 1.0f,
		-0.5f,  0.5f,  0.5f,   -1.0f, 0.0f, 0.0f,   1.0f, 1.0f,
		-0.5f,  0.5f, -0.5f,   -1.0f, 0.0f, 0.0f,   0.0f, 1.0f,
		-0.5f, -0.5f, -0.5f,   -1.0f, 0.0f, 0.0f,   0.0f, 0.0f,

		// Right face (+X)
		 0.5f, -0.5f,  0.5f,    1.0f, 0.0f, 0.0f,   0.0f, 0.0f,
		 0.5f, -0.5f, -0.5f,    1.0f, 0.0f, 0.0f,   1.0f, 0.0f,
		 0.5f,  0.5f, -0.5f,    1.0f, 0.0f, 0.0f,   1.0f, 1.0f,
		 0.5f,  0.5f, -0.5f,    1.0f, 0.0f, 0.0f,   1.0f, 1.0f,
		 0.5f,  0.5f,  0.5f,    1.0f, 0.0f, 0.0f,   0.0f, 1.0f,
		 0.5f, -0.5f,  0.5f,    1.0f, 0.0f, 0.0f,   0.0f, 0.0f,

		 // Bottom face (-Y)
		 -0.5f, -0.5f, -0.5f,    0.0f,-1.0f, 0.0f,   0.0f, 0.0f,
		  0.5f, -0.5f, -0.5f,    0.0f,-1.0f, 0.0f,   1.0f, 0.0f,
		  0.5f, -0.5f,  0.5f,    0.0f,-1.0f, 0.0f,   1.0f, 1.0f,
		  0.5f, -0.5f,  0.5f,    0.0f,-1.0f, 0.0f,   1.0f, 1.0f,
		 -0.5f, -0.5f,  0.5f,    0.0f,-1.0f, 0.0f,   0.0f, 1.0f,
		 -0.5f, -0.5f, -0.5f,    0.0f,-1.0f, 0.0f,   0.0f, 0.0f,

		 // Top face (+Y)
		 -0.5f,  0.5f,  0.5f,    0.0f, 1.0f, 0.0f,   0.0f, 0.0f,
		  0.5f,  0.5f,  0.5f,    0.0f, 1.0f, 0.0f,   1.0f, 0.0f,
		  0.5f,  0.5f, -0.5f,    0.0f, 1.0f, 0.0f,   1.0f, 1.0f,
		  0.5f,  0.5f, -0.5f,    0.0f, 1.0f, 0.0f,   1.0f, 1.0f,
		 -0.5f,  0.5f, -0.5f,    0.0f, 1.0f, 0.0f,   0.0f, 1.0f,
		 -0.5f,  0.5f,  0.5f,    0.0f, 1.0f, 0.0f,   0.0f, 0.0f
	};

	Mesh cubeMesh(vertices, std::size(vertices));

	if (!cubeMesh.isValid()) {
		return -1;
	}

	// load the maps. Texture owns the GPU resource and frees it on scope exit.
	Texture diffuseMap(MAGE_TEXTURE_DIR "/container2.png");
	Texture specularMap(MAGE_TEXTURE_DIR "/container2_specular.png");

	if (!diffuseMap.isValid() || !specularMap.isValid()) {
		return -1;
	}

	// the container material references the textures above (it does not copy them)
	const Material container{ &diffuseMap, &specularMap, 32.0f };

	const Light light{
		glm::vec3(1.0f, 0.7f, 0.7f),    // position
		glm::vec3(0.2f),                // ambient: low
		glm::vec3(0.5f),                // diffuse: the light's actual colour, a bit dimmed
		glm::vec3(1.0f)                 // specular: full strength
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

		glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

		// calculate the camera matrices once per frame
		glm::mat4 view = camera.getViewMatrix();

		glm::mat4 projection = glm::perspective(glm::radians(camera.getFov()), static_cast<float>(width) / static_cast<float>(height), 0.1f, 100.0f);

		// FIX: the animation block moved here from the lamp pass. It runs BEFORE
		// any shader is activated, so the values are ready when we upload them
		// to the lighting shader.
		float t = static_cast<float>(glfwGetTime());

		glm::vec3 lightColor(
			0.7f + 0.3f * std::sin(t * 2.0f),
			0.7f + 0.3f * std::sin(t * 0.7f),
			0.7f + 0.3f * std::sin(t * 1.3f)
		);

		// copy the base light, then override its colour-dependent parts
		Light animated = light;
		animated.diffuse = lightColor * 0.5f;
		animated.ambient = animated.diffuse * 0.2f;

		// render the surface cube
		lightingShader.use();

		container.upload(lightingShader, "uMaterial");   // binds maps and sets samplers
		animated.upload(lightingShader, "uLight");       // animated light, not the static one
		lightingShader.setVec3("uViewPos", camera.getPosition());

		// Calculate the model and normal matrices.
		glm::mat4 model(1.0f);

		glm::mat3 normalMatrix = glm::transpose(glm::inverse(glm::mat3(model)));

		// upload transformation matrices
		lightingShader.setMat4("uModel", model);
		lightingShader.setMat4("uView", view);
		lightingShader.setMat4("uProjection", projection);
		lightingShader.setMat3("uNormalMatrix", normalMatrix);

		cubeMesh.draw();

		// render the light source cube
		lampShader.use();

		// FIX: the animation block and the animated.upload(lightingShader, ...)
		// line were removed from here. lightColor is declared earlier in the loop.
		lampShader.setVec3("uLightColor", lightColor);

		glm::mat4 lampModel(1.0f);

		lampModel = glm::translate(lampModel, light.position);
		lampModel = glm::scale(lampModel, glm::vec3(0.2f));

		lampShader.setMat4("uModel", lampModel);
		lampShader.setMat4("uView", view);
		lampShader.setMat4("uProjection", projection);

		cubeMesh.draw();

		glfwSwapBuffers(window);
	}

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