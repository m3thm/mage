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
#include <array>
#include <string>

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
void processInput(GLFWwindow* window, bool& flashlightEnabled, Camera& camera, float deltaTime
) {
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

	// Toggle the flashlight on a new key press.
	static bool lKeyWasPressed = false;

	bool lKeyDown =
		glfwGetKey(window, GLFW_KEY_L) == GLFW_PRESS;

	if (lKeyDown && !lKeyWasPressed)
	{
		flashlightEnabled = !flashlightEnabled;
	}

	lKeyWasPressed = lKeyDown;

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

	const Material container{ diffuseMap, specularMap, 32.0f };

	const glm::vec3 cubePositions[] = {
	{ 0.0f,  0.0f,   0.0f },
	{ 2.0f,  0.0f,  -3.0f },
	{ -2.0f,  0.0f,  -4.0f },
	{ 1.5f,  1.0f,  -7.0f },
	{ -1.5f, -1.0f,  -9.0f },
	{ 3.0f,  0.0f, -12.0f },
	{ -3.0f,  0.0f, -15.0f }
	};

	// Must match MAX_LIGHTS in lighting.frag.
	constexpr std::size_t maxLights = 8;

	std::array<Light, 6> lights{};

	static_assert(lights.size() <= maxLights, "Too many lights for the lighting shader");

	Light& sun = lights[0];

	sun.type = LightType::Directional;
	sun.direction = glm::vec3(-0.2f, -1.0f, -0.3f);
	sun.ambient = glm::vec3(0.08f);
	sun.diffuse = glm::vec3(0.3f);
	sun.specular = glm::vec3(0.2f);

	const glm::vec3 pointPositions[] = {
		{ 1.0f,  0.7f,   0.7f },
		{ -2.5f,  1.0f,  -2.5f },
		{ 2.5f,  1.5f,  -8.0f },
		{ -2.0f,  0.5f, -12.0f }
	};

	const glm::vec3 pointColors[] = {
		{ 1.0f, 0.2f, 0.2f },  // Red
		{ 0.2f, 0.4f, 1.0f },  // Blue
		{ 0.2f, 1.0f, 0.4f },  // Green
		{ 1.0f, 0.6f, 0.2f }   // Orange
	};

	static_assert(std::size(pointPositions) == std::size(pointColors), "Point light position and colour counts must match");
	static_assert(std::size(pointPositions) + 2 == lights.size(), "Light array must fit point lights, sun and flashlight");

	for (std::size_t i = 0; i < std::size(pointPositions); ++i)
	{
		Light& point = lights[i + 1];

		point.type = LightType::Point;
		point.position = pointPositions[i];

		point.ambient = pointColors[i] * 0.01f;
		point.diffuse = pointColors[i] * 0.8f;
		point.specular = pointColors[i];

		point.constant = 1.0f;
		point.linear = 0.09f;
		point.quadratic = 0.032f;
	}

	Light& flashlight = lights.back();

	flashlight.type = LightType::Spot;

	flashlight.ambient = glm::vec3(0.0f);
	flashlight.diffuse = glm::vec3(1.0f);
	flashlight.specular = glm::vec3(1.0f);

	flashlight.constant = 1.0f;
	flashlight.linear = 0.09f;
	flashlight.quadratic = 0.032f;

	flashlight.innerAngle = 12.5f;
	flashlight.outerAngle = 17.5f;

	bool flashlightEnabled = true;

	double lastFrameTime = glfwGetTime();

	// Render loop
	while (!glfwWindowShouldClose(window))
	{
		glfwPollEvents();

		if (glfwWindowShouldClose(window)) {
			break;
		}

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

		processInput(window, flashlightEnabled, camera, deltaTime);

		glViewport(0, 0, width, height);

		glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

		// calculate the camera matrices once per frame
		glm::mat4 view = camera.getViewMatrix();

		glm::mat4 projection = glm::perspective(glm::radians(camera.getFov()), static_cast<float>(width) / static_cast<float>(height), 0.1f, 100.0f);

		// Update the camera-mounted flashlight.
		flashlight.position = camera.getPosition();
		flashlight.direction = camera.getFront();

		// The flashlight is the last element in our array.
		// Exclude it from the active count when switched off.
		const std::size_t activeLightCount = lights.size() - (flashlightEnabled ? 0 : 1);

		lightingShader.use();

		// Upload shared material properties.
		container.upload(lightingShader, "uMaterial");

		// Tell the shader how many lights to evaluate.
		lightingShader.setInt("uLightCount", static_cast<int>(activeLightCount));

		// Upload every active light.
		for (std::size_t i = 0; i < activeLightCount; ++i)
		{
			lights[i].upload(lightingShader, "uLights[" + std::to_string(i) + "]");
		}

		lightingShader.setVec3("uViewPos", camera.getPosition());

		// Camera matrices are shared by all objects.
		lightingShader.setMat4("uView", view);
		lightingShader.setMat4("uProjection", projection);

		// Draw each instance of the cube mesh.
		for (std::size_t i = 0;
			i < std::size(cubePositions);
			++i)
		{
			glm::mat4 model(1.0f);

			model = glm::translate(model, cubePositions[i]);

			float angle = 20.0f * static_cast<float>(i);

			model = glm::rotate(model, glm::radians(angle), glm::vec3(1.0f, 0.3f, 0.5f));

			glm::mat3 normalMatrix = glm::transpose(glm::inverse(glm::mat3(model)));

			lightingShader.setMat4("uModel", model);

			lightingShader.setMat3("uNormalMatrix", normalMatrix);

			cubeMesh.draw();
		}

		// Render visual markers for the point lights.
		lampShader.use();

		// These matrices are shared by all lamp instances.
		lampShader.setMat4("uView", view);
		lampShader.setMat4("uProjection", projection);

		for (std::size_t i = 0; i < activeLightCount; ++i)
		{
			const Light& light = lights[i];

			// Only point lights need visible lamp markers.
			if (light.type != LightType::Point)
			{
				continue;
			}

			lampShader.setVec3("uLightColor", light.diffuse);
			glm::mat4 lampModel(1.0f);
			lampModel = glm::translate(lampModel, light.position);
			lampModel = glm::scale(lampModel, glm::vec3(0.2f));
			lampShader.setMat4("uModel", lampModel);
			cubeMesh.draw();
		}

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