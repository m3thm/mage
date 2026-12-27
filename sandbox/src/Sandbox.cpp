#include "Sandbox.h"

#include <mage/core/Application.h>
#include <mage/core/Input.h>
#include <mage/core/Window.h>
#include <mage/core/Log.h>
#include <mage/core/Paths.h>
#include <mage/core/Transform.h>
#include <mage/core/Handle.h>
#include <mage/core/MeshBuilder.h>
#include <mage/core/ModelData.h>
#include <mage/core/TextureData.h>
#include <mage/core/AABB.h>
#include <mage/assets/GltfLoader.h>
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
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>
#include <exception>
#include <filesystem>

namespace {

	struct SceneObject {
		mage::Transform transform;

		mage::MeshHandle mesh;
		mage::MaterialHandle material;

		std::uint32_t flags = 0;
		bool enabled = true;
	};

	struct SceneModel {
		mage::ModelHandle model;
		mage::Transform transform;

		std::uint32_t flags = mage::RenderFlags::CastsShadow;
	};

	struct SceneLight {
		mage::Light light;
		bool enabled = true;
	};

	struct Scene {
		std::vector<SceneObject> objects;
		std::vector<SceneObject> spheres;
		bool showSphereGrid = true;
		bool diffuseIbl = true;
		bool specularIbl = true;
		int skyPreview = 0; // 0 = source, 1 = irradiance, 2 = GGX
		float prefilterMip = 0.0f;
		float diffuseIblStrength = 1.0f;
		std::vector<SceneModel> models;
		std::vector<SceneLight> lights;

		mage::Light flashlight;
		bool flashlightEnabled = false;

		mage::AABB debugDemoBox;
		bool showDebugLines = false;
		bool showObjectBounds = false;

		float exposure = 1.0f;

		mage::ShadowSettings shadowSettings;
	};

	struct FrameTiming {
		float frameMs = 0.0f;
		float fps = 0.0f;
		bool hasSample = false;
	};

	constexpr int skyboxFaceSize = 256;

	glm::vec3 cubemapFaceDirection(mage::CubemapFace face, float u, float v) {
		const float s = 2.0f * u - 1.0f;
		const float t = 2.0f * v - 1.0f;

		switch (face) {
		case mage::CubemapFace::PositiveX:
			return glm::normalize(glm::vec3(1.0f, -t, -s));
		case mage::CubemapFace::NegativeX:
			return glm::normalize(glm::vec3(-1.0f, -t, s));
		case mage::CubemapFace::PositiveY:
			return glm::normalize(glm::vec3(s, 1.0f, t));
		case mage::CubemapFace::NegativeY:
			return glm::normalize(glm::vec3(s, -1.0f, -t));
		case mage::CubemapFace::PositiveZ:
			return glm::normalize(glm::vec3(s, -t, 1.0f));
		case mage::CubemapFace::NegativeZ:
			return glm::normalize(glm::vec3(-s, -t, -1.0f));
		default:
			return glm::vec3(0.0f, 0.0f, -1.0f);
		}
	}

	glm::vec3 evaluateSky(const glm::vec3& direction, const glm::vec3& sunDirection) {
		const glm::vec3 zenith(0.035f, 0.11f, 0.36f);
		const glm::vec3 horizon(0.95f, 0.52f, 0.30f);
		const glm::vec3 ground(0.035f, 0.045f, 0.075f);

		glm::vec3 color;

		if (direction.y >= 0.0f) {
			const float blend = std::pow(1.0f - direction.y, 3.0f);
			color = glm::mix(zenith, horizon, blend);
		}
		else {
			const float blend = std::pow(std::clamp(-direction.y / 0.35f, 0.0f, 1.0f), 0.7f);
			color = glm::mix(horizon, ground, blend);
		}

		const float sunAmount = glm::max(glm::dot(direction, sunDirection), 0.0f);

		color += glm::vec3(1.0f, 0.65f, 0.30f) * (0.28f * std::pow(sunAmount, 8.0f));
		color += glm::vec3(1.0f, 0.88f, 0.66f) * (0.75f * std::pow(sunAmount, 512.0f));

		return color;
	}

	std::uint8_t encodeSrgbByte(float linear) {
		const float clamped = std::clamp(linear, 0.0f, 1.0f);

		const float encoded = clamped <= 0.0031308f
			? clamped * 12.92f
			: 1.055f * std::pow(clamped, 1.0f / 2.4f) - 0.055f;

		return static_cast<std::uint8_t>(
			std::lround(std::clamp(encoded, 0.0f, 1.0f) * 255.0f)
			);
	}

	mage::CubemapData makeProceduralSkyCubemap(int faceSize, const glm::vec3& sunDirection) {
		mage::CubemapData cubemap;

		for (std::size_t faceIndex = 0; faceIndex < cubemap.faces.size(); ++faceIndex) {
			mage::TextureData& face = cubemap.faces[faceIndex];

			face.width = faceSize;
			face.height = faceSize;
			face.encoding = mage::TextureEncoding::SRGB;
			face.pixels.resize(mage::TextureData::byteCountFor(faceSize, faceSize));

			for (int y = 0; y < faceSize; ++y) {
				const float v = (static_cast<float>(y) + 0.5f) / static_cast<float>(faceSize);

				for (int x = 0; x < faceSize; ++x) {
					const float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(faceSize);

					const glm::vec3 direction = cubemapFaceDirection(
						static_cast<mage::CubemapFace>(faceIndex), u, v);
					const glm::vec3 color = evaluateSky(direction, sunDirection);

					const std::size_t offset = (
						static_cast<std::size_t>(y) * static_cast<std::size_t>(faceSize) +
						static_cast<std::size_t>(x)
						) * 4;

					face.pixels[offset] = encodeSrgbByte(color.r);
					face.pixels[offset + 1] = encodeSrgbByte(color.g);
					face.pixels[offset + 2] = encodeSrgbByte(color.b);
					face.pixels[offset + 3] = 255;
				}
			}
		}

		return cubemap;
	}

	bool submitScene(const Scene& scene, const mage::RenderView& view, mage::Renderer& renderer) {
		if (!renderer.setShadowSettings(scene.shadowSettings)) {
			return false;
		}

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

		const auto& visibleObjects = scene.showSphereGrid ? scene.spheres : scene.objects;
		
		for (const auto& object : visibleObjects) {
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

		for (const auto& model : scene.models) {
			if (scene.showSphereGrid) continue;
			if (!renderer.submitModel(model.model, model.transform.getMatrix(), model.flags)) {
				allAccepted = false;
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
		std::size_t pointLightIndex) {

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

		ImGui::SeparatorText("Material lab");
		ImGui::Checkbox("PBR sphere grid", &scene.showSphereGrid);
		if (scene.showSphereGrid) {
			ImGui::TextDisabled("Roughness: 0.05 to 1, left to right");
			ImGui::TextDisabled("Metallic: 0 to 1, top to bottom");
		}

		ImGui::SeparatorText("Environment");
		ImGui::Checkbox("Diffuse IBL", &scene.diffuseIbl);
		ImGui::Checkbox("Specular IBL", &scene.specularIbl);
		ImGui::SliderFloat("Diffuse strength", &scene.diffuseIblStrength,
			0.0f, 4.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
		
		const char* const previews[] = { "Original sky", "Diffuse irradiance", "GGX prefilter" };
		ImGui::Combo("Sky preview", &scene.skyPreview, previews, 3);
		if (scene.skyPreview == 2) {
			ImGui::SliderFloat("Prefilter mip", &scene.prefilterMip,
				0.0f, 4.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
			ImGui::Text("Roughness %.3f", scene.prefilterMip / 4.0f);
		}

		ImGui::SeparatorText("Lights");
		ImGui::Checkbox("Directional light", &scene.lights[directionalLightIndex].enabled);
		ImGui::Checkbox("Point light", &scene.lights[pointLightIndex].enabled);
		ImGui::Checkbox("Flashlight", &scene.flashlightEnabled);

		ImGui::SeparatorText("Shadows");
		ImGui::Checkbox(
			"Directional light casts shadows",
			&scene.lights[directionalLightIndex].light.castsShadows
		);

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

	const glm::vec3 sunDirection = glm::normalize(glm::vec3(0.55f, 0.8f, 0.7f));

	const auto root = Paths::executableDirectory();
	const auto panorama = root / "assets" / "environments" / "workshop.hdr";

	CubemapHandle skybox;

	try {
		if (std::filesystem::exists(panorama)) {
			const auto hdr = ImageLoader::loadHDR(panorama);
			skybox = renderer.createHdrCubemap(hdr, 512);
			if (!skybox.valid()) {
				Log::error("HDR capture failed: ", panorama.u8string());
				return -1;
			}
			Log::info("HDR sky ready: ", hdr.width, " x ", hdr.height,
				" -> six 512 x 512 faces");
		}
		else {
			Log::info("No workshop.hdr found. Using procedural sky.");
			const auto skyData = makeProceduralSkyCubemap(skyboxFaceSize, sunDirection);
			if (!skyData.isValid()) {
				Log::error("Failed to generate procedural sky cubemap");
				return -1;
			}
			skybox = renderer.createCubemap(skyData);
		}
	}
	catch (const std::exception& error) {
		Log::error("Skybox initialization failed: ", error.what());
		return -1;
	}

	if (!skybox.valid() || !renderer.setSkybox(skybox)) {
		Log::error("Failed to set skybox");
		return -1;
	}

	const auto irradiance = renderer.createIrradianceCubemap(skybox);
	if (!irradiance.valid()) {
		Log::error("Diffuse IBL bake failed");
		return -1;
	}
	Log::info("Diffuse IBL ready: six 32 x 32 faces");

	const auto prefiltered = renderer.createPrefilteredCubemap(skybox);
	if (!prefiltered.valid()) {
		Log::error("Specular environment prefilter failed");
		return -1;
	}
	Log::info("GGX prefilter ready: five levels, 128 to 8 pixels per face");

	const auto shaderDir = root / "shaders";

	const auto textureDir = root / "assets" / "textures";

	const auto shader = renderer.createShader(shaderDir / "pbr.vert", shaderDir / "pbr.frag");

	const auto mesh = renderer.createMesh(MeshBuilder::makeCube());

	if (!shader.valid() || !mesh.valid()) {
		return -1;
	}

	ModelHandle crystalModel;
	ModelHandle latticeModel;

	try {
		const ModelData crystalData = GltfLoader::load(
			root / "assets" / "models" / "crystal_cluster.gltf"
		);

		crystalModel = renderer.createModel(crystalData, shader);
		latticeModel = renderer.createModel(GltfLoader::load(
			root / "assets" / "models" / "sun_lattice.gltf"), shader);
	}
	catch (const std::exception& error) {
		Log::error("Failed to load a demonstration model: ", error.what());
		return -1;
	}

	if (!crystalModel.valid() || !latticeModel.valid()) {
		Log::error("Failed to create a demonstration model");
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

	MaterialDesc crate;

	crate.shader = shader;

	crate.textures[slotIndex(TextureSlot::BaseColor)] = crateTexture;

	crate.params.baseColor = glm::vec4(1.0f);
	crate.params.metallic = 0.0f;
	crate.params.roughness = 0.65f;

	const auto crateMaterial = renderer.createMaterial(crate);

	if (!crateMaterial.valid()) {
		return -1;
	}

	MaterialDesc ground;

	ground.shader = shader;

	ground.params.baseColor = color::srgbToLinear(glm::vec4(0.24f, 0.28f, 0.33f, 1.0f));

	ground.params.metallic = 0.0f;
	ground.params.roughness = 0.8f;

	const auto groundMaterial = renderer.createMaterial(ground);

	if (!groundMaterial.valid()) {
		return -1;
	}

	// Add the scene and application loop below.
	Scene scene;

	const auto sphereMesh = renderer.createMesh(MeshBuilder::makeSphere());
	if (!sphereMesh.valid()) {
		Log::error("Failed to create the material lab sphere");
		return -1;
	}

	constexpr float roughnessValues[] = { 0.05f, 0.25f, 0.5f, 0.75f, 1.0f };
	constexpr float spacing = 1.05f;
	scene.spheres.reserve(25);

	for (int row = 0; row < 5; ++row) {
		for (int column = 0; column < 5; ++column) {
			MaterialDesc desc{};
			desc.shader = shader;
			desc.params.baseColor = color::srgbToLinear(
				glm::vec4(0.86f, 0.40f, 0.18f, 1.0f));
			desc.params.metallic = static_cast<float>(row) * 0.25f;
			desc.params.roughness = roughnessValues[column];

			SceneObject sphere{};
			sphere.mesh = sphereMesh;
			sphere.material = renderer.createMaterial(desc);
			if (!sphere.material.valid()) {
				Log::error("Failed to create sphere material at ", row, ", ", column);
				return -1;
			}

			const float x = (static_cast<float>(column) - 2.0f) * spacing;
			const float y = 0.8f + (2.0f - static_cast<float>(row)) * spacing;
			sphere.transform.setPosition(glm::vec3(x, y, -1.6f));
			sphere.transform.setScale(glm::vec3(0.44f));
			sphere.flags = 0u; // No cast shadows between comparison samples.
			scene.spheres.push_back(sphere);
		}
	}

	SceneObject floorObject;

	floorObject.mesh = mesh;
	floorObject.material = groundMaterial;

	floorObject.transform.setPosition(glm::vec3(0.0f, -1.2f, -1.6f));
	floorObject.transform.setScale(glm::vec3(7.5f, 0.4f, 7.0f));

	scene.objects.push_back(floorObject);

	SceneObject crateObject;

	crateObject.mesh = mesh;
	crateObject.material = crateMaterial;

	crateObject.transform.setPosition(glm::vec3(-1.0f, -0.45f, -1.75f));
	crateObject.transform.setScale(glm::vec3(1.1f));
	crateObject.flags = mage::RenderFlags::CastsShadow;

	scene.objects.push_back(crateObject);

	SceneModel crystalObject;

	crystalObject.model = crystalModel;
	crystalObject.transform.setPosition(glm::vec3(1.0f, -1.0f, -1.75f));
	crystalObject.transform.setRotation(glm::angleAxis(glm::radians(-18.0f), glm::vec3(0.0f, 1.0f, 0.0f)));
	crystalObject.transform.setScale(glm::vec3(0.95f));
	crystalObject.flags = mage::RenderFlags::CastsShadow;

	scene.models.push_back(crystalObject);

	SceneModel lattice;
	lattice.model = latticeModel;
	lattice.transform.setPosition(glm::vec3(0.0f, -1.0f, -2.45f));
	lattice.transform.setScale(glm::vec3(1.32f, 1.65f, 1.0f));
	lattice.flags = mage::RenderFlags::CastsShadow;
	scene.models.push_back(lattice);

	mage::Light keyLight;

	keyLight.type = mage::LightType::Directional;
	keyLight.rayDirection = -sunDirection;
	keyLight.tint = color::srgbToLinear(glm::vec3(1.0f, 0.94f, 0.82f));
	keyLight.strength = 1.0f;
	keyLight.castsShadows = true;

	mage::Light accentLight;

	accentLight.type = mage::LightType::Point;
	accentLight.position = glm::vec3(1.6f, 1.85f, 0.6f);
	accentLight.tint = color::srgbToLinear(glm::vec3(1.0f, 0.78f, 0.48f));
	accentLight.strength = 1.8f;
	accentLight.falloffDistance = 4.0f;

	const std::size_t directionalLightIndex = scene.lights.size();
	scene.lights.push_back(SceneLight{ keyLight, true });

	const std::size_t pointLightIndex = scene.lights.size();
	scene.lights.push_back(SceneLight{ accentLight, false });

	scene.debugDemoBox.expand(accentLight.position - glm::vec3(0.25f));
	scene.debugDemoBox.expand(accentLight.position + glm::vec3(0.25f));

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

				drawDiagnosticsPanel(frameTiming, previousStats, uiMode, scene, directionalLightIndex, pointLightIndex);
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

			view.irradiance = irradiance;
			view.prefiltered = scene.specularIbl ? prefiltered : CubemapHandle{};
			view.diffuseIblStrength = scene.diffuseIbl ? scene.diffuseIblStrength : 0.0f;
			
			CubemapHandle visibleSky = skybox;
			view.skyboxPreviewLod = -1.0f;
			if (scene.skyPreview == 1) {
				visibleSky = irradiance;
			}
			else if (scene.skyPreview == 2) {
				visibleSky = prefiltered;
				view.skyboxPreviewLod = scene.prefilterMip;
			}

			if (!renderer.setSkybox(visibleSky)) {
				Log::error("Failed to select environment preview");
				app.getWindow().requestClose();
				return;
			}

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
