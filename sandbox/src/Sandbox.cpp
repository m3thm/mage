#include "Sandbox.h"

#include <mage/core/Application.h>
#include <mage/core/Input.h>
#include <mage/core/Window.h>
#include <mage/core/Log.h>
#include <mage/core/Paths.h>
#include <mage/core/Transform.h>
#include <mage/core/Handle.h>
#include <mage/core/MeshBuilder.h>
#include <mage/core/TextureData.h>
#include <mage/assets/ImageLoader.h>
#include <mage/render/Renderer.h>
#include <mage/render/Camera.h>
#include <mage/render/FlyCameraController.h>
#include <mage/render/Material.h>
#include <mage/render/Light.h>
#include <mage/render/RenderView.h>
#include <mage/gfx/DebugOutput.h>
#include <mage/gfx/DebugOutput.h>
#include <mage/gfx/ImGuiLayer.h>
#include <imgui.h>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <vector>
#include <cstdint>
#include <cstddef>

namespace {

	struct SceneObject {
		mage::Transform transform;

		mage::MeshHandle mesh;
		mage::MaterialHandle material;

		std::uint32_t flags = 0;
	};

	struct Scene {
		std::vector<SceneObject> objects;
		std::vector<mage::Light> lights;

		mage::Light flashlight;
		bool flashlightEnabled = false;
	};

	bool submitScene(const Scene& scene, const mage::RenderView& view, mage::Renderer& renderer) {
		if (!renderer.beginFrame(view)) {
			return false;
		}

		bool allAccepted = true;

		for (const auto& light : scene.lights) {
			if (!renderer.submitLight(light)) {
				allAccepted = false;
			}
		}

		if (scene.flashlightEnabled) {
			if (!renderer.submitLight(scene.flashlight)) {
				allAccepted = false;
			}
		}

		for (const auto& object : scene.objects) {
			const mage::RenderItem item{ object.mesh, object.material, object.transform.getMatrix(), object.flags };

			if (!renderer.submit(item)) {
				allAccepted = false;
			}
		}

		const bool completed = renderer.endFrame();

		return allAccepted && completed;
	}

	void drawImGuiSmokeTest() {
		ImGui::SetNextWindowPos(ImVec2(16.0f, 16.0f), ImGuiCond_Once);
		ImGui::Begin("Mage");
		ImGui::Text("Dear ImGui %s", IMGUI_VERSION);
		ImGui::TextUnformatted("Lifecycle and backbuffer rendering are active.");
		ImGui::End();
	}
}

int runSandbox(mage::Application& app, bool debugOutputEnabled) {
	using namespace mage;

	Renderer renderer;

	if (!renderer.init()) {
		return -1;
	}

	const auto root = Paths::executableDirectory();

	const auto shaderDir = root / "shaders";

	const auto textureDir = root / "assets" / "textures";

	const auto shader = renderer.createShader(shaderDir / "phong.vert", shaderDir / "phong.frag");
	const auto unlitShader = renderer.createShader(shaderDir / "unlit.vert", shaderDir / "unlit.frag");

	const auto mesh = renderer.createMesh(MeshBuilder::makeCube());

	if (!shader.valid() || !unlitShader.valid() || !mesh.valid()) {
		return -1;
	}

	TextureHandle crateTexture;

	{
		const TextureData pixels = ImageLoader::loadRGBA8(textureDir / "Wood_Crate_001_basecolor.jpg", TextureEncoding::Linear, ImageLoader::RowOrder::BottomFirst);

		if (!pixels.isValid()) {
			Log::error("Failed to load crate image");
			return -1;
		}

		crateTexture = renderer.createTexture(pixels);
	}

	if (!crateTexture.valid()) {
		Log::error("Failed to create crate texture");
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

	MaterialDesc crate;

	crate.shader = shader;

	crate.textures[slotIndex(TextureSlot::BaseColor)] = crateTexture;

	crate.params.baseColor = glm::vec4(1.0f);
	crate.params.specularStrength = 0.10f;
	crate.params.shininess = 12.0f;

	const auto crateMaterial = renderer.createMaterial(crate);

	if (!crateMaterial.valid()) {
		return -1;
	}

	MaterialDesc ground;

	ground.shader = shader;

	ground.params.baseColor = glm::vec4(0.24f, 0.28f, 0.33f, 1.0f);

	ground.params.specularStrength = 0.04f;
	ground.params.shininess = 12.0f;

	const auto groundMaterial = renderer.createMaterial(ground);

	if (!groundMaterial.valid()) {
		return -1;
	}

	// Add the scene and application loop below.
	Scene scene;

	scene.objects.resize(2);

	scene.objects[0].mesh = mesh;
	scene.objects[0].material = materialA;

	scene.objects[0].transform.setPosition(glm::vec3(-1.15f, 0.3f, 0.0f));

	scene.objects[1].mesh = mesh;
	scene.objects[1].material = materialB;
	scene.objects[1].transform.setPosition(glm::vec3(1.05f, 0.65f, -0.8f));
	scene.objects[1].transform.setScale(glm::vec3(0.85f, 1.4f, 0.85f));
	scene.objects[0].transform.setRotation(glm::angleAxis(glm::radians(27.0f), glm::normalize(glm::vec3(0.4f, 1.0f, 0.15f))));
	scene.objects[1].transform.setRotation(glm::angleAxis(glm::radians(-34.0f), glm::normalize(glm::vec3(0.3f, 1.0f, 0.5f))));

	SceneObject floorObject;

	floorObject.mesh = mesh;
	floorObject.material = groundMaterial;

	floorObject.transform.setPosition(glm::vec3(0.0f, -1.2f, -1.6f));
	floorObject.transform.setScale(glm::vec3(7.5f, 0.4f, 7.0f));

	scene.objects.push_back(floorObject);

	SceneObject crateObject;

	crateObject.mesh = mesh;
	crateObject.material = crateMaterial;

	crateObject.transform.setPosition(glm::vec3(0.0f, -0.45f, -2.2f));
	crateObject.transform.setScale(glm::vec3(1.1f));

	scene.objects.push_back(crateObject);

	mage::Light keyLight;

	keyLight.type = mage::LightType::Directional;
	keyLight.rayDirection =	glm::vec3(-0.55f, -0.8f, -0.7f);
	keyLight.tint = glm::vec3(1.0f, 0.94f, 0.82f);
	keyLight.strength = 0.32f;

	mage::Light accentLight;

	accentLight.type = mage::LightType::Point;
	accentLight.position = glm::vec3(1.6f, 1.85f, 0.6f);
	accentLight.tint = glm::vec3(1.0f, 0.78f, 0.48f);
	accentLight.strength = 1.8f;
	accentLight.falloffDistance = 4.0f;

	constexpr bool directionalEnabled = true;
	constexpr bool pointEnabled = true;

	if (directionalEnabled) {
		scene.lights.push_back(keyLight);
	}

	if (pointEnabled) {
		scene.lights.push_back(accentLight);

		MaterialDesc marker;

		marker.shader = unlitShader;

		marker.params.baseColor = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
		marker.params.emissive = glm::vec4(accentLight.tint, 0.0f);

		const auto markerMaterial = renderer.createMaterial(marker);

		if (!markerMaterial.valid()) {
			return -1;
		}

		SceneObject markerObject;

		markerObject.mesh = mesh;
		markerObject.material = markerMaterial;
		markerObject.transform.setPosition(accentLight.position);
		markerObject.transform.setScale(glm::vec3(0.14f));

		scene.objects.push_back(markerObject);
	}

	scene.flashlight.type = LightType::Spot;

	scene.flashlight.tint = glm::vec3(0.93f, 0.97f, 1.0f);

	scene.flashlight.strength = 1.2f;
	scene.flashlight.falloffDistance = 4.5f;

	scene.flashlight.innerHalfAngleDegrees = 8.0f;
	scene.flashlight.outerHalfAngleDegrees = 19.0f;

	Camera camera(glm::vec3(0.0f, 0.8f, 5.5f));

	FlyCameraController controller;

	float elapsedTime = 0.0f;
	std::size_t frameNumber = 0;
	RendererStats previousStats{};

	gfx::ImGuiLayer imgui;

	if (!imgui.init(app.getWindow())) {
		return -1;
	}

	return app.run(
		[&](Window& window,
			const Input& input,
			float deltaTime) {

				if (input.pressed(Key::Escape)) {
					window.requestClose();
					return;
				}

				imgui.beginFrame();

				elapsedTime += deltaTime;

				if (input.pressed(Key::F1)) {
					renderer.setWireframe(false);
				}

				if (input.pressed(Key::F2)) {
					renderer.setWireframe(true);
				}

				if (input.pressed(Key::L)) {
					scene.flashlightEnabled = !scene.flashlightEnabled;
				}

				controller.update(camera, input, deltaTime);

				drawImGuiSmokeTest();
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

			if (scene.flashlightEnabled) {
				scene.flashlight.position = camera.getPosition();

				scene.flashlight.rayDirection = camera.getFront();
			}

			if (!submitScene(scene, view, renderer)) {
				Log::error("Scene submission or rendering failed");
			}
			else {
				++frameNumber;

				const RendererStats stats = renderer.getStats();

				const bool changed =
					stats.submittedItems != previousStats.submittedItems ||
					stats.queuedItems != previousStats.queuedItems ||
					stats.renderedItems != previousStats.renderedItems ||
					stats.skippedItems != previousStats.skippedItems ||
					stats.frustumCulled != previousStats.frustumCulled ||
					stats.drawCalls != previousStats.drawCalls ||
					stats.shaderBinds != previousStats.shaderBinds ||
					stats.materialBinds != previousStats.materialBinds ||
					stats.meshBinds != previousStats.meshBinds ||
					stats.stateChanges != previousStats.stateChanges;

				if (frameNumber <= 2 || changed) {
					Log::info(
						"Frame: ", frameNumber,
						" | Submitted: ", stats.submittedItems,
						" | Queued: ", stats.queuedItems,
						" | Rendered: ", stats.renderedItems,
						" | Culled: ", stats.frustumCulled,
						" | Skipped: ", stats.skippedItems,
						" | Draw calls: ", stats.drawCalls,
						" | Shader binds: ", stats.shaderBinds,
						" | Material binds: ", stats.materialBinds,
						" | Mesh binds: ", stats.meshBinds,
						" | State changes: ", stats.stateChanges
					);
				}

				previousStats = stats;
			}

			imgui.endFrame();

			if (!debugOutputEnabled) {
				gfx::checkErrors("Renderer preview frame");
			}
		}
	);
}
