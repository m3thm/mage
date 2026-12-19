#include "Sandbox.h"
#include <mage/core/Application.h>
#include <mage/core/Input.h>
#include <mage/core/Window.h>
#include <mage/gfx/ShaderProgram.h>
#include <mage/gfx/GpuMesh.h>
#include <mage/gfx/GpuTexture.h>
#include <mage/assets/ImageLoader.h>
#include <mage/gfx/FrameCommands.h>
#include <mage/gfx/DebugOutput.h>
#include <mage/render/Camera.h>
#include <mage/render/FlyCameraController.h>
#include "LegacyMaterial.h"
#include "LegacyLight.h"
#include <mage/core/MeshBuilder.h>
#include <mage/core/ResourcePool.h>
#include <mage/render/Renderer.h>
#include <mage/core/Log.h>
#include <mage/core/Transform.h>
#include <mage/core/Handle.h>
#include <cstdint>
#include <filesystem>
#include <vector>
#include <cassert>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <mage/core/Paths.h>
#include <iterator>
#include <array>
#include <string>
#include <cmath>
#include <utility>

using mage::Camera;
using mage::ShaderProgram;
using mage::GpuMesh;
using mage::LegacyMaterial;
using mage::Input;
using mage::Key;
using mage::Window;
using mage::FlyCameraController;
using mage::Vertex;
using mage::GpuTexture;
using mage::TextureData;
using mage::TextureEncoding;
using mage::ResourcePool;

namespace ImageLoader = mage::ImageLoader;

struct SceneObject {
	mage::Transform transform;

	mage::MeshHandle mesh;
	mage::MaterialHandle material;

	std::uint32_t flags = 0;
};

// handle keyboard input
static void processInput(Window& window, const Input& input, bool& flashlightEnabled) {
	if (!input.isFocused()) {
		return;
	}

	if (input.pressed(Key::Escape)) {
		window.requestClose();
	}

	if (input.held(Key::F1) || input.pressed(Key::F1)) {
		mage::gfx::setWireframe(false);
	}

	if (input.held(Key::F2) || input.pressed(Key::F2)) {
		mage::gfx::setWireframe(true);
	}

	if (input.pressed(Key::L)) {
		flashlightEnabled = !flashlightEnabled;
	}
}

int runLegacySandbox(mage::Application& app, bool debugOutputEnabled) {
	using mage::legacy::Light;
	using mage::legacy::LightType;

	const auto root = mage::Paths::executableDirectory();
	const auto shaderDir = root / "shaders";
	const auto textureDir = root / "assets" / "textures";

	Camera camera(glm::vec3(0.0f, 0.0f, 4.0f));

	auto lightingShader = ShaderProgram::fromFiles(shaderDir / "lighting.vert", shaderDir / "lighting.frag");

	if (!lightingShader.isValid()) {
		return -1;
	}

	auto lampShader = ShaderProgram::fromFiles(shaderDir / "lamp.vert", shaderDir / "lamp.frag");

	if (!lampShader.isValid()) {
		return -1;
	}

	const auto cubeData = mage::MeshBuilder::makeCube();

#ifndef NDEBUG

	assert(cubeData.vertices.size() == 24);
	assert(cubeData.indices.size() == 36);
	assert(cubeData.submeshes.size() == 1);

	assert(cubeData.submeshes[0].firstIndex == 0);
	assert(cubeData.submeshes[0].indexCount == 36);

	assert(cubeData.bounds.isValid());

	assert(glm::length(cubeData.bounds.minimum - glm::vec3(-0.5f)) < 1e-5f);
	assert(glm::length(cubeData.bounds.maximum - glm::vec3(0.5f)) < 1e-5f);

	for (std::size_t i = 0;
		i < cubeData.indices.size();
		i += 3) {

		const Vertex& a = cubeData.vertices.at(cubeData.indices[i]);
		const Vertex& b = cubeData.vertices.at(cubeData.indices[i + 1]);
		const Vertex& c = cubeData.vertices.at(cubeData.indices[i + 2]);
		const glm::vec3 geometricNormal = glm::cross(b.position - a.position, c.position - a.position);

		assert(glm::dot(geometricNormal, a.normal) > 0.0f);
	}

	for (const auto& vertex : cubeData.vertices) {
		const glm::vec3 tangent(vertex.tangent);

		assert(std::abs(glm::length(vertex.normal) - 1.0f) < 1e-5f);
		assert(std::abs(glm::length(tangent) - 1.0f) < 1e-5f);
		assert(std::abs(glm::dot(vertex.normal, tangent)) < 1e-5f);
		assert(vertex.tangent.w == 1.0f);
	}

#endif

	mage::ResourcePool<GpuMesh, mage::MeshTag> meshPool;

	GpuMesh uploadedMesh(cubeData);

	if (!uploadedMesh.isValid()) {
		return -1;
	}

	const mage::MeshHandle cubeHandle =
		meshPool.add(std::move(uploadedMesh));

	// load the maps. Texture owns the GPU resource and frees it on scope exit.
	GpuTexture diffuseMap(ImageLoader::loadRGBA8(
			textureDir / "Wood_Crate_001_basecolor.jpg",

			// Temporary compatibility with the legacy
			// lighting and display pipeline.
			TextureEncoding::Linear,

			ImageLoader::RowOrder::BottomFirst
		)
	);

	TextureData specularData;

	specularData.width = 1;
	specularData.height = 1;
	specularData.encoding = TextureEncoding::Linear;
	specularData.pixels = {64, 64, 64, 255};

	GpuTexture specularMap(specularData);

	if (!diffuseMap.isValid() || !specularMap.isValid()) {
		return -1;
	}

	const LegacyMaterial container{ diffuseMap, specularMap, 32.0f };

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

	FlyCameraController cameraController;

	if (!debugOutputEnabled) {
		mage::gfx::checkErrors("Renderer initialization");
	}

	// Render loop
	return app.run(

		[&](Window& window,
			const Input& input,
			float deltaTime) {
				processInput(window, input, flashlightEnabled);
				cameraController.update(camera, input, deltaTime);
			},

		[&](mage::FramebufferSize size) {
			const GpuMesh* cubeMesh = meshPool.get(cubeHandle);

			assert(cubeMesh != nullptr);

			if (!cubeMesh) {
				return;
			}

			const int width = size.width;
			const int height = size.height;

			mage::gfx::clearFrame(width, height, 0.1f, 0.1f, 0.1f, 1.0f);

			// calculate the camera matrices once per frame
			glm::mat4 view = camera.getViewMatrix();

			const float aspectRatio = static_cast<float>(width) / static_cast<float>(height);
			const glm::mat4 projection = camera.getProjectionMatrix(aspectRatio);

			// Update the camera-mounted flashlight.
			flashlight.position = camera.getPosition();
			flashlight.direction = camera.getFront();

			// The flashlight is the last element in our array.
			// Exclude it from the active count when switched off.
			const std::size_t activeLightCount = lights.size() - (flashlightEnabled ? 0 : 1);

			lightingShader.activate();

			// Upload shared material properties.
			container.upload(lightingShader, "uMaterial");

			// Tell the shader how many lights to evaluate.
			lightingShader.write("uLightCount", static_cast<int>(activeLightCount));

			// Upload every active light.
			for (std::size_t i = 0; i < activeLightCount; ++i)
			{
				lights[i].upload(lightingShader, "uLights[" + std::to_string(i) + "]");
			}

			lightingShader.write("uViewPos", camera.getPosition());

			// Camera matrices are shared by all objects.
			lightingShader.write("uView", view);
			lightingShader.write("uProjection", projection);

			// Draw each instance of the cube mesh.
			for (std::size_t i = 0; i < std::size(cubePositions); ++i) {
				glm::mat4 model(1.0f);

				model = glm::translate(model, cubePositions[i]);

				float angle = 20.0f * static_cast<float>(i);
				model = glm::rotate(model, glm::radians(angle), glm::vec3(1.0f, 0.3f, 0.5f));

				glm::mat3 normalMatrix = glm::transpose(glm::inverse(glm::mat3(model)));

				lightingShader.write("uModel", model);
				lightingShader.write("uNormalMatrix", normalMatrix);

				cubeMesh->drawSubmesh(0);
			}

			// Render visual markers for the point lights.
			lampShader.activate();

			// These matrices are shared by all lamp instances.
			lampShader.write("uView", view);
			lampShader.write("uProjection", projection);

			for (std::size_t i = 0; i < activeLightCount; ++i) {
				const Light& light = lights[i];

				// Only point lights need visible lamp markers.
				if (light.type != LightType::Point)
				{
					continue;
				}

				lampShader.write("uLightColor", light.diffuse);
				glm::mat4 lampModel(1.0f);
				lampModel = glm::translate(lampModel, light.position);
				lampModel = glm::scale(lampModel, glm::vec3(0.2f));
				lampShader.write("uModel", lampModel);
				cubeMesh->drawSubmesh(0);
			}

			if (!debugOutputEnabled) {
				mage::gfx::checkErrors("End of frame");
			}
		}
	);
}

int runRendererPreview(mage::Application& app, bool debugOutputEnabled) {
	using namespace mage;

	Renderer renderer;

	if (!renderer.init()) {
		return -1;
	}

	const auto shaderDir = Paths::executableDirectory() / "shaders";

	const auto shader = renderer.createShader(shaderDir / "phong.vert", shaderDir / "phong.frag");

	const auto mesh = renderer.createMesh(MeshBuilder::makeCube());

	if (!shader.valid() || !mesh.valid()) {
		return -1;
	}

	MaterialDesc teal;
	teal.shader = shader;
	teal.params.baseColor = glm::vec4(0.15f, 0.55f, 0.55f, 1.0f);
	teal.params.specularStrength = 0.35f;
	teal.params.shininess = 54.0f;

	MaterialDesc amber;
	amber.shader = shader;
	amber.params.baseColor = glm::vec4(0.84f, 0.43f, 0.12f, 1.0f);
	amber.params.specularStrength = 0.12f;
	amber.params.shininess = 9.0f;

	const auto materialA = renderer.createMaterial(teal);

	const auto materialB = renderer.createMaterial(amber);

	if (!materialA.valid() || !materialB.valid()) {
		return -1;
	}

	// Add the scene and application loop below.
	std::array<SceneObject, 2> objects{};

	objects[0].mesh = mesh;
	objects[0].material = materialA;
	objects[0].transform.setPosition(glm::vec3(-1.15f, 0.3f, 0.0f));

	objects[1].mesh = mesh;
	objects[1].material = materialB;
	objects[1].transform.setPosition(glm::vec3(1.05f, 0.65f, -0.8f));
	objects[1].transform.setScale(glm::vec3(0.85f, 1.4f, 0.85f));

	objects[0].transform.setRotation(glm::angleAxis(glm::radians(27.0f), glm::normalize(glm::vec3(0.4f, 1.0f, 0.15f))));
	objects[1].transform.setRotation(glm::angleAxis(glm::radians(-34.0f), glm::normalize(glm::vec3(0.3f, 1.0f, 0.5f))));

	mage::Light keyLight;

	keyLight.type = mage::LightType::Directional;
	keyLight.rayDirection =	glm::vec3(-0.55f, -0.8f, -0.7f);
	keyLight.tint = glm::vec3(1.0f, 0.94f, 0.82f);
	keyLight.strength = 0.32f;

	mage::Light accentLight;

	accentLight.type = mage::LightType::Point;
	accentLight.position = glm::vec3(1.6f, 1.85f, 0.6f);
	accentLight.tint = glm::vec3(0.28f, 0.72f, 1.0f);
	accentLight.strength = 1.15f;
	accentLight.falloffDistance = 3.2f;

	constexpr bool directionalEnabled = true;
	constexpr bool pointEnabled = true;

	mage::Light flashlight;

	flashlight.type = mage::LightType::Spot;

	flashlight.tint = glm::vec3(0.93f, 0.97f, 1.0f);

	flashlight.strength = 1.2f;
	flashlight.falloffDistance = 4.5f;

	flashlight.innerHalfAngleDegrees = 8.0f;
	flashlight.outerHalfAngleDegrees = 19.0f;

	bool flashlightEnabled = false;

	Camera camera(glm::vec3(0.0f, 0.8f, 5.5f));

	FlyCameraController controller;

	float elapsedTime = 0.0f;

	return app.run(
		[&](Window& window,
			const Input& input,
			float deltaTime) {

				elapsedTime += deltaTime;

				if (input.pressed(Key::Escape)) {
					window.requestClose();
				}

				if (input.pressed(Key::F1)) {
					renderer.setWireframe(false);
				}

				if (input.pressed(Key::F2)) {
					renderer.setWireframe(true);
				}

				if (input.pressed(Key::L)) {
					flashlightEnabled = !flashlightEnabled;
				}

				controller.update(camera, input, deltaTime);
		},

		[&](FramebufferSize size) {
			renderer.onResize(size.width, size.height);

			const float aspect = static_cast<float>(size.width) / static_cast<float>(size.height);

			RenderView view;

			view.view = camera.getViewMatrix();
			view.projection = camera.getProjectionMatrix(aspect);
			view.position = camera.getPosition();

			view.nearPlane = camera.getNearPlane();
			view.farPlane = camera.getFarPlane();

			view.timeSeconds = elapsedTime;

			if (!renderer.beginFrame(view)) {
				return;
			}

			if (directionalEnabled) {
				if (!renderer.submitLight(keyLight)) {
					Log::error("Directional light submission failed");
				}
			}

			if (pointEnabled) {
				if (!renderer.submitLight(accentLight)) {
					Log::error("Point light submission failed");
				}
			}

			if (flashlightEnabled) {
				flashlight.position = camera.getPosition();
				flashlight.rayDirection = camera.getFront();

				if (!renderer.submitLight(flashlight)) {
					Log::error("Flashlight submission failed");
				}
			}

			for (const auto& object : objects) {
				renderer.submit({object.mesh, object.material, object.transform.getMatrix(), object.flags});
			}

			if (!renderer.endFrame()) {
				Log::error("Preview frame failed");
			}

			if (!debugOutputEnabled) {
				gfx::checkErrors("Renderer preview frame");
			}
		}
	);
}
