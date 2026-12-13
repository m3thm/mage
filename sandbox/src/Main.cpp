#include <glad/glad.h> // always include glad before glfw.
#include <GLFW/glfw3.h>
#include <mage/gfx/Shader.h>
#include <mage/render/Camera.h>
#include <mage/gfx/Mesh.h>
#include <mage/render/Material.h>
#include <mage/render/Light.h>
#include <mage/core/Geometry.h>
#include <mage/core/Log.h>
#include <mage/gfx/DebugOutput.h>
#include <mage/core/Window.h>
#include <mage/gfx/Context.h>
#include <mage/core/Input.h>
#include <iostream>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <iterator>
#include <algorithm>
#include <cmath>
#include <array>
#include <string>

using mage::Camera;
using mage::Shader;
using mage::Mesh;
using mage::Texture;
using mage::Material;
using mage::Light;
using mage::LightType;
using mage::Input;
using mage::Key;
using mage::Window;

namespace Geometry = mage::Geometry;

// handle keyboard input
void processInput(Window& window, const Input& input, bool& flashlightEnabled, Camera& camera,float deltaTime) {
	if (!input.isFocused()) {
		return;
	}

	if (input.pressed(Key::Escape)) {
		window.requestClose();
	}

	if (input.held(Key::F1) || input.pressed(Key::F1)) {
		glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
	}

	if (input.held(Key::F2) || input.pressed(Key::F2)) {
		glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
	}

	if (input.pressed(Key::L)) {
		flashlightEnabled = !flashlightEnabled;
	}

	const auto mouseDelta = input.getMouseDelta();
	camera.processMouseMovement(mouseDelta.x,mouseDelta.y);

	const auto scrollDelta = input.getScrollDelta();
	camera.processMouseScroll(scrollDelta.y);

	float forward = 0.0f;
	float right = 0.0f;

	if (input.held(Key::W)) {
		forward += 1.0f;
	}

	if (input.held(Key::S)) {
		forward -= 1.0f;
	}

	if (input.held(Key::A)) {
		right -= 1.0f;
	}

	if (input.held(Key::D)) {
		right += 1.0f;
	}

	camera.move(forward, right, deltaTime);
}

int runRenderer(Window& window, Input& input, Camera& camera, bool debugOutputEnabled)
{
	Shader lightingShader(MAGE_SHADER_DIR "/lighting.vert", MAGE_SHADER_DIR "/lighting.frag");

	if (!lightingShader.isValid()) {
		return -1;
	}

	Shader lampShader(MAGE_SHADER_DIR "/lamp.vert", MAGE_SHADER_DIR "/lamp.frag");

	if (!lampShader.isValid()) {
		return -1;
	}

	Mesh cubeMesh(Geometry::cubeVertices, std::size(Geometry::cubeVertices));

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

	if (!debugOutputEnabled) {
		mage::gfx::checkErrors("Renderer initialization");
	}

	// Render loop
	while (!window.shouldClose())
	{
		window.pollEvents();

		if (window.shouldClose()) {
			break;
		}

		// Preserve our viewport resizing fix
		const auto size = window.getFramebufferSize();

		const int width = size.width;
		const int height = size.height;

		// minimized window check.
		if (window.isIconified() || width == 0 || height == 0) {
			// deliberately discards temporary input events collected while the application is suspended, 
			// preventing accumulated mouse movements or other inputs from being applied upon restoration.
			window.waitEvents();
			input.clearFrameEvents();

			lastFrameTime = glfwGetTime();
			continue;
		}

		// calculate elapsed time since previous frame
		double currentFrameTime = glfwGetTime();
		float deltaTime = static_cast<float>(currentFrameTime - lastFrameTime);
		lastFrameTime = currentFrameTime;

		// prevent excesively large movement after a stall
		deltaTime = std::clamp(deltaTime, 0.0f, 0.1f);

		processInput(window, input, flashlightEnabled, camera, deltaTime);

		input.clearFrameEvents();
		// The second closing check ensures that pressing Escape does not unnecessarily render another frame.
		if (window.shouldClose()) {
			break;
		}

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

		if (!debugOutputEnabled) {
			mage::gfx::checkErrors("End of frame");
		}

		window.swapBuffers();
	}

	return 0;
}

int main() {
	mage::WindowDesc desc;

	desc.width = 800;
	desc.height = 600;
	desc.title = "mage";
	desc.vsync = true;

	mage::Window window(desc);

	if (!window.isValid()) {
		return -1;
	}

	// initialize GLAD.
	if (!mage::gfx::initializeOpenGL(mage::Window::getProcAddress)) {
		return -1;
	}

	bool debugOutputEnabled = false;

#ifndef NDEBUG
	debugOutputEnabled = mage::gfx::enableDebugOutput();

	if (!debugOutputEnabled) {
		mage::Log::info("Using OpenGL error-checking fallback");
	}
#endif

	// Enable depth testing for 3D rendering
	glEnable(GL_DEPTH_TEST);

	Camera camera;
	Input input(window);
	input.setCursorCaptured(true);

	return runRenderer(window, input, camera, debugOutputEnabled);

}