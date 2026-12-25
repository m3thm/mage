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
#include <mage/core/AABB.h>
#include <mage/assets/ImageLoader.h>
#include <mage/render/Renderer.h>
#include <mage/render/Camera.h>
#include <mage/render/FlyCameraController.h>
#include <mage/render/Material.h>
#include <mage/render/Light.h>
#include <mage/render/RenderView.h>
#include <mage/gfx/DebugOutput.h>
#include <mage/gfx/ImGuiLayer.h>
#include <mage/core/Color.h>
#include <mage/core/CubemapData.h>
#include <imgui.h>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <vector>
#include <cstdint>
#include <cstddef>
#include <array>

namespace {

	struct SceneObject {
		mage::Transform transform;

		mage::MeshHandle mesh;
		mage::MaterialHandle material;

		std::uint32_t flags = 0;
		bool enabled = true;
	};

	struct SceneLight {
		mage::Light light;
		bool enabled = true;
	};

	struct Scene {
		std::vector<SceneObject> objects;
		std::vector<SceneLight> lights;

		mage::Light flashlight;
		bool flashlightEnabled = false;

		mage::AABB debugDemoBox;
		bool showDebugLines = true;
		bool showObjectBounds = true;

		float exposure = 1.0f;
	};

	struct FrameTiming {
		float frameMs = 0.0f;
		float fps = 0.0f;
		bool hasSample = false;
	};

	mage::CubemapData makeProbeCubemap() {
		constexpr int size = 4;

		constexpr std::array<std::array<std::uint8_t, 4>, mage::cubemapFaceIndex(mage::CubemapFace::Count)> colors = { {
			{ 255, 64, 64, 255 },
			{ 64, 192, 64, 255 },
			{ 64, 64, 255, 255 },
			{ 255, 192, 64, 255 },
			{ 192, 64, 255, 255 },
			{ 64, 192, 255, 255 }
		} };

		mage::CubemapData cubemap;

		for (std::size_t i = 0; i < cubemap.faces.size(); ++i) {
			mage::TextureData& face = cubemap.faces[i];

			face.width = size;
			face.height = size;
			face.encoding = mage::TextureEncoding::SRGB;
			face.pixels.resize(mage::TextureData::byteCountFor(size, size));

			for (std::size_t offset = 0; offset < face.pixels.size(); offset += 4) {
				face.pixels[offset] = colors[i][0];
				face.pixels[offset + 1] = colors[i][1];
				face.pixels[offset + 2] = colors[i][2];
				face.pixels[offset + 3] = colors[i][3];
			}
		}

		return cubemap;
	}

	bool smokeTestCubemapUpload(mage::Renderer& renderer) {
		const mage::CubemapData data = makeProbeCubemap();

		if (!data.isValid()) {
			mage::Log::error("Procedural cubemap data is invalid");
			return false;
		}

		const mage::CubemapHandle cubemap = renderer.createCubemap(data);

		if (!cubemap.valid() || !renderer.isAlive(cubemap)) {
			mage::Log::error("Cubemap upload smoke check failed");
			return false;
		}

		renderer.destroy(cubemap);

		if (renderer.isAlive(cubemap)) {
			mage::Log::error("Cubemap destruction smoke check failed");
			return false;
		}

		mage::Log::info("Cubemap upload smoke check passed");
		return true;
	}

	bool submitScene(const Scene& scene, const mage::RenderView& view, mage::Renderer& renderer) {
		if (!renderer.beginFrame(view)) {
			return false;
		}

		bool allAccepted = true;

		for (const auto& entry : scene.lights) {
			if (entry.enabled && !renderer.submitLight(entry.light)) {
				allAccepted = false;
			}
		}

		if (scene.flashlightEnabled) {
			if (!renderer.submitLight(scene.flashlight)) {
				allAccepted = false;
			}
		}

		for (const auto& object : scene.objects) {
			if (!object.enabled) {
				continue;
			}

			const glm::mat4 world = object.transform.getMatrix();
			const mage::RenderItem item{ object.mesh, object.material, world, object.flags };

			if (!renderer.submit(item)) {
				allAccepted = false;
				continue;
			}

			if (scene.showObjectBounds) {
				const auto localBounds = renderer.getMeshBounds(object.mesh);

				if (!localBounds) {
					allAccepted = false;
					continue;
				}

				const mage::AABB worldBounds = localBounds->transformed(world);

				if (!worldBounds.isValid() || !renderer.submitDebugBox(worldBounds, glm::vec3(0.35f, 0.95f, 0.55f))) {
					allAccepted = false;
				}
			}
		}

		if (scene.showDebugLines) {
			const glm::vec3 markerCenter = scene.debugDemoBox.center();

			if (!renderer.submitDebugBox(scene.debugDemoBox, glm::vec3(1.0f, 0.82f, 0.35f))) {
				allAccepted = false;
			}

			if (!renderer.submitDebugLine(
				markerCenter,
				glm::vec3(markerCenter.x, -1.0f, markerCenter.z),
				glm::vec3(0.35f, 0.75f, 0.95f))) {
				allAccepted = false;
			}
		}

		const bool completed = renderer.endFrame();

		return allAccepted && completed;
	}

	void applyImGuiInteractionMode(bool uiMode) {
		constexpr int interactionFlags = ImGuiConfigFlags_NoMouse | ImGuiConfigFlags_NoKeyboard;
		ImGuiIO& io = ImGui::GetIO();

		if (uiMode) {
			io.ConfigFlags &= ~interactionFlags;
		}
		else {
			io.ConfigFlags |= interactionFlags;
		}
	}

	void drawDiagnosticsPanel(
		const FrameTiming& timing,
		const mage::RendererStats& stats,
		bool uiMode,
		Scene& scene,
		std::size_t directionalLightIndex,
		std::size_t pointLightIndex,
		std::size_t pointMarkerIndex) {

		ImGui::SetNextWindowPos(ImVec2(16.0f, 16.0f), ImGuiCond_Once);
		ImGui::SetNextWindowSize(ImVec2(360.0f, 0.0f), ImGuiCond_Once);
		ImGui::Begin("Diagnostics");

		ImGui::SeparatorText("Frame");
		if (timing.hasSample) {
			ImGui::Text("Frame interval: %.2f ms (%.1f FPS)", timing.frameMs, timing.fps);
		}
		else {
			ImGui::TextUnformatted("Frame interval: measuring...");
		}
		ImGui::TextDisabled("Wall-clock interval, not GPU execution time");

		ImGui::SeparatorText("Renderer (last rendered frame)");
		ImGui::Text("Submitted %zu | Queued %zu | Rendered %zu",
			stats.submittedItems, stats.queuedItems, stats.renderedItems);
		ImGui::Text("Frustum culled %zu | Skipped %zu",
			stats.frustumCulled, stats.skippedItems);
		ImGui::Text("Draw calls %zu | State changes %zu",
			stats.drawCalls, stats.stateChanges);
		ImGui::Text("Binds: shader %zu | material %zu | mesh %zu",
			stats.shaderBinds, stats.materialBinds, stats.meshBinds);

		ImGui::SeparatorText("Lights");
		ImGui::Checkbox("Directional light", &scene.lights[directionalLightIndex].enabled);
		ImGui::Checkbox("Point light", &scene.lights[pointLightIndex].enabled);
		scene.objects[pointMarkerIndex].enabled = scene.lights[pointLightIndex].enabled;
		ImGui::Checkbox("Flashlight", &scene.flashlightEnabled);

		ImGui::SeparatorText("Presentation");
		ImGui::SliderFloat("Exposure", &scene.exposure, 0.1f, 4.0f, "%.2f");

		ImGui::SeparatorText("Debug");
		ImGui::Checkbox("Debug lines (box + line)", &scene.showDebugLines);
		ImGui::Checkbox("Object bounds (world-space AABB)", &scene.showObjectBounds);

		ImGui::SeparatorText("Input");
		ImGui::Text("Mode: %s", uiMode ? "UI (cursor released)" : "Camera (cursor captured)");
		ImGui::TextDisabled("F3 toggles UI / camera mode");
		ImGui::TextDisabled("F1/F2/L act in camera mode");

		ImGui::End();
	}
}

int runSandbox(mage::Application& app, bool debugOutputEnabled) {
	using namespace mage;

	constexpr int msaaSamples = 4;

	Renderer renderer;

	if (!renderer.init(msaaSamples)) {
		return -1;
	}

	if (!smokeTestCubemapUpload(renderer)) {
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
		const TextureData pixels = ImageLoader::loadRGBA8(textureDir / "Wood_Crate_001_basecolor.jpg", TextureEncoding::SRGB, ImageLoader::RowOrder::BottomFirst);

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
	teal.params.baseColor = color::srgbToLinear(glm::vec4(0.15f, 0.55f, 0.55f, 1.0f));
	teal.params.specularStrength = 0.35f;
	teal.params.shininess = 54.0f;

	MaterialDesc amber;
	amber.shader = shader;
	amber.params.baseColor = color::srgbToLinear(glm::vec4(0.84f, 0.43f, 0.12f, 1.0f));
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

	ground.params.baseColor = color::srgbToLinear(glm::vec4(0.24f, 0.28f, 0.33f, 1.0f));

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
	keyLight.tint = color::srgbToLinear(glm::vec3(1.0f, 0.94f, 0.82f));
	keyLight.strength = 0.32f;

	mage::Light accentLight;

	accentLight.type = mage::LightType::Point;
	accentLight.position = glm::vec3(1.6f, 1.85f, 0.6f);
	accentLight.tint = color::srgbToLinear(glm::vec3(1.0f, 0.78f, 0.48f));
	accentLight.strength = 1.8f;
	accentLight.falloffDistance = 4.0f;

	const std::size_t directionalLightIndex = scene.lights.size();
	scene.lights.push_back(SceneLight{ keyLight, true });

	const std::size_t pointLightIndex = scene.lights.size();
	scene.lights.push_back(SceneLight{ accentLight, true });

	scene.debugDemoBox.expand(accentLight.position - glm::vec3(0.25f));
	scene.debugDemoBox.expand(accentLight.position + glm::vec3(0.25f));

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

	const std::size_t pointMarkerIndex = scene.objects.size();
	scene.objects.push_back(markerObject);

	scene.flashlight.type = LightType::Spot;

	scene.flashlight.tint = color::srgbToLinear(glm::vec3(0.93f, 0.97f, 1.0f));

	scene.flashlight.strength = 1.2f;
	scene.flashlight.falloffDistance = 4.5f;

	scene.flashlight.innerHalfAngleDegrees = 8.0f;
	scene.flashlight.outerHalfAngleDegrees = 19.0f;

	Camera camera(glm::vec3(0.0f, 0.8f, 5.5f));

	FlyCameraController controller;

	float elapsedTime = 0.0f;
	std::size_t frameNumber = 0;
	RendererStats previousStats{};

	bool uiMode = false;

	constexpr float frameTimingWindowSeconds = 0.25f;
	float frameTimingAccumulator = 0.0f;
	std::size_t frameTimingSamples = 0;
	FrameTiming frameTiming{};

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

				if (input.pressed(Key::F3)) {
					uiMode = !uiMode;
					app.getInput().setCursorCaptured(!uiMode);
				}

				applyImGuiInteractionMode(uiMode);

				imgui.beginFrame();

				const float rawDeltaTime = app.getTime().getRawDeltaTime();

				frameTimingAccumulator += rawDeltaTime;
				++frameTimingSamples;

				if (frameTimingAccumulator >= frameTimingWindowSeconds) {
					frameTiming.frameMs = (frameTimingAccumulator / static_cast<float>(frameTimingSamples)) * 1000.0f;
					frameTiming.fps = frameTiming.frameMs > 0.0f ? 1000.0f / frameTiming.frameMs : 0.0f;
					frameTiming.hasSample = true;

					frameTimingAccumulator = 0.0f;
					frameTimingSamples = 0;
				}

				elapsedTime += deltaTime;

				if (!uiMode) {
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
				}

				drawDiagnosticsPanel(frameTiming, previousStats, uiMode, scene, directionalLightIndex, pointLightIndex, pointMarkerIndex);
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
			view.exposure = scene.exposure;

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
