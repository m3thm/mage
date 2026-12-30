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
#include <mage/assets/GltfLoader.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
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
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>
#include <exception>
#include <filesystem>
#include <string>
#include <glm/gtc/type_ptr.hpp>

namespace {

	struct LabSphere {
		mage::Transform transform;
		mage::MaterialHandle material;
	};

	struct Choice {
		std::string label;
		mage::MaterialHandle handle;
	};

	struct Scene {
		bool viewport = false;
		bool farTest = false;
		bool shadows[3] = { false,true,true };
		mage::ModelHandle wizard{};
		float head = 25, chest = 8, right = 28, elbow = 40, left = -20;
		bool boxes = false;
		float boxSize = 24.0f;
		std::vector<Choice> choices[3];
		int selected[3] = {};
		bool rejected = false;
		int selection = 0;
		mage::ModelHandle floor{}, helmet{}, vase{};
		mage::MeshHandle sphereMesh;
		std::vector<LabSphere> spheres;
		mage::Light directional;
		bool directionalEnabled = true;
		bool diffuseIbl = true;
		bool specularIbl = true;
		int skyPreview = 0; // 0 = source, 1 = irradiance, 2 = GGX
		float prefilterMip = 0.0f;
		// Farm Field supplies broad sky fill. The directional light supplies the sun.
		float diffuseIblStrength = 0.35f;
		float specularIblStrength = 1.0f;

		mage::Light flashlight;
		bool flashlightEnabled = false;

		float exposure = 1.0f;
		mage::ColorSettings color{ mage::ToneMapper::Filmic };
		bool fogEnabled = false;
		mage::FogSettings fog{ { 0.55f, 0.65f, 0.8f }, 0.035f, 1.0f, 0.0f, 0.0f };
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

	glm::vec3 modelOffset(const Scene& scene) {
		return glm::vec3(scene.selection == 1 && scene.farTest ? 100.0f : 0.0f, 0, 0);
	}

	void collectMaterials(Scene& scene, const mage::ResourceManager& rm) {
		for (std::size_t i = 0; i < scene.spheres.size(); ++i) {
			scene.choices[0].push_back({ "Row " + std::to_string(i / 5 + 1) +
				", column " + std::to_string(i % 5 + 1), scene.spheres[i].material });
		}
		const auto append = [&](mage::ModelHandle model, const char* name, int id = 1) {
			auto& list = scene.choices[id];
			const auto* nodes = rm.modelNodes(model);
			if (!nodes) return;
			for (const auto& node : *nodes) {
				if (!node.mesh) continue;
				const auto* parts = rm.meshPrimitives(model, *node.mesh);
				if (!parts) continue;
				for (const auto& part : *parts) {
					if (std::any_of(list.begin(), list.end(), [&](const Choice& c) {
						return c.handle == part.material;
						})) continue;
					list.push_back({ std::string(name) + " #" +
						std::to_string(part.material.index), part.material });
				}
			}
			};
		append(scene.floor, "Floor");
		append(scene.helmet, "Helmet");
		append(scene.vase, "Vase / flowers");
		append(scene.floor, "Floor", 2);
		append(scene.wizard, "Mage", 2);
	}

	void editMaterial(Scene& scene, mage::ResourceManager& rm) {
		if (!ImGui::CollapsingHeader("Material editor")) return;
		const auto& list = scene.choices[scene.selection];
		if (list.empty()) return;
		auto& index = scene.selected[scene.selection];
		if (ImGui::BeginCombo("Material", list[index].label.c_str())) {
			for (int i = 0; i < static_cast<int>(list.size()); ++i) {
				if (ImGui::Selectable(list[i].label.c_str(), index == i)) {
					index = i;
					scene.rejected = false;
				}
			}
			ImGui::EndCombo();
		}
		const auto handle = list[index].handle;
		auto copy = rm.getMaterial(handle);
		if (!copy) {
			ImGui::TextDisabled("Material unavailable");
			return;
		}
		auto& p = copy->params;
		bool changed = ImGui::ColorEdit4("Base (linear)", glm::value_ptr(p.baseColor),
			ImGuiColorEditFlags_Float);
		const auto clamp = ImGuiSliderFlags_AlwaysClamp;
		changed |= ImGui::SliderFloat("Metallic", &p.metallic, 0, 1, "%.3f", clamp);
		changed |= ImGui::SliderFloat("Roughness", &p.roughness, 0, 1, "%.3f", clamp);
		changed |= ImGui::DragFloat3("Emission RGB", glm::value_ptr(p.emissive),
			0.02f, 0.0f, 32.0f, "%.2f", clamp);
		const char* modes[] = { "Opaque", "Cutout", "Blend" };
		int mode = static_cast<int>(copy->state.blend);
		if (ImGui::Combo("Blend mode", &mode, modes, 3)) {
			copy->state.blend = static_cast<mage::BlendMode>(mode);
			copy->state.depthTest = true;
			copy->state.depthWrite = mode != 2;
			changed = true;
		}
		changed |= ImGui::SliderFloat("Alpha cutoff", &p.alphaCutoff, 0, 1, "%.3f", clamp);
		if (changed) scene.rejected = !rm.updateMaterial(handle, *copy);
		if (scene.rejected) ImGui::TextDisabled("Edit rejected. Previous values retained.");
		if (scene.selection != 0) ImGui::TextWrapped("All instances share this material.");
	}

	bool submitScene(const Scene& scene, const mage::RenderView& view, mage::Renderer& renderer) {
		if (!renderer.beginFrame(view)) {
			return false;
		}

		bool allAccepted = true;
		if (scene.directionalEnabled && !renderer.submitLight(scene.directional)) {
			allAccepted = false;
		}
		if (scene.flashlightEnabled && !renderer.submitLight(scene.flashlight)) {
			allAccepted = false;
		}

		if (scene.selection == 0) {
			for (const auto& sphere : scene.spheres) {
				const mage::RenderItem item{
					scene.sphereMesh, sphere.material, sphere.transform.getMatrix(), mage::RenderFlags::CastsShadow
				};
				if (!renderer.submit(item)) {
					allAccepted = false;
				}
			}
		}
		else {
			const auto place = [&](mage::ModelHandle model, glm::vec3 position, float scale) {
				const auto world = glm::scale(glm::translate(glm::mat4(1.0f),
					position + modelOffset(scene)),
					glm::vec3(scale));
					if (!renderer.submitModel(model, world, mage::RenderFlags::CastsShadow)) {
						allAccepted = false;
					}
				};
			place(scene.floor, glm::vec3(0), 1);
			if (scene.selection == 1) {
				place(scene.helmet, glm::vec3(-0.64f, 0.72936f, 0), 0.5f);
				place(scene.vase, glm::vec3(0.68f, 0, 0), 6);
			}
			else {
				const auto* nodes = renderer.resources().modelNodes(scene.wizard);
				if (!nodes) allAccepted = false;
				else {
					mage::Pose local;
					for (const auto& n : *nodes) {
						auto m = n.local;
						const auto turn = [&](float angle, glm::vec3 axis) {
							auto pivot = m[3];
							m = glm::rotate(glm::mat4(1), glm::radians(angle), axis) * m;
							m[3] = pivot;
							};
						if (n.name == "head") turn(scene.head, { 0,1,0 });
						if (n.name == "chest") turn(scene.chest, { 1,0,0 });
						if (n.name == "upperarm.r") turn(-scene.right, { 0,0,1 });
						if (n.name == "upperarm.l") turn(scene.left, { 0,0,1 });
						if (n.name == "lowerarm.r") turn(scene.elbow, { 0,0,1 });
						local.push_back(m);
					}
					for (int i = 0; i < 2; ++i) {
						auto root = glm::translate(glm::mat4(1), glm::vec3(i ? 1.28f : -1.28f, 0, 0));
						if (!renderer.submitModel(scene.wizard, root, mage::RenderFlags::CastsShadow,
							i ? &local : nullptr, scene.boxes)) allAccepted = false;
					}
				}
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
		Scene& scene, mage::ResourceManager& rm) {

		ImGui::SetNextWindowPos(ImVec2(16.0f, 16.0f), ImGuiCond_Once);
		ImGui::SetNextWindowSize(ImVec2(400.0f, 620.0f), ImGuiCond_FirstUseEver);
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

		const char* const choices[] = { "Material lab","Model Showcase","Skinning Lab" };
		if (ImGui::Combo("Scene", &scene.selection, choices, 3)) scene.rejected = false;
		if (scene.selection == 2) {
			ImGui::TextDisabled("Left: rest | Right: manual pose");
			ImGui::SliderFloat("Head", &scene.head, -60, 60);
			ImGui::SliderFloat("Torso", &scene.chest, -30, 30);
			ImGui::SliderFloat("Right arm", &scene.right, -90, 90);
			ImGui::SliderFloat("Right elbow", &scene.elbow, 0, 110);
			ImGui::SliderFloat("Left arm", &scene.left, -90, 90);
			if (ImGui::Button("Reset pose"))
				scene.head = scene.chest = scene.right = scene.elbow = scene.left = 0;
			ImGui::Checkbox("Posed bounds", &scene.boxes);
		}
		ImGui::Checkbox("Viewport window", &scene.viewport);
		if (scene.selection == 1) ImGui::Checkbox("Far shadow test", &scene.farTest);
		ImGui::Checkbox("Shadows", &scene.shadows[scene.selection]);
		ImGui::SliderFloat("Shadow box width", &scene.boxSize, 1, 64, "%.1f",
	    ImGuiSliderFlags_AlwaysClamp);
		editMaterial(scene, rm);
		if (scene.selection == 0) {
			ImGui::TextDisabled("Roughness: 0.05 to 1, left to right");
			ImGui::TextDisabled("Metallic: 0 to 1, top to bottom");
		}

		ImGui::SeparatorText("Environment");
		ImGui::Checkbox("Diffuse IBL", &scene.diffuseIbl);
		ImGui::Checkbox("Specular IBL", &scene.specularIbl);
		ImGui::SliderFloat("Diffuse strength", &scene.diffuseIblStrength,
			0.0f, 4.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);

		ImGui::SliderFloat("Specular strength", &scene.specularIblStrength,
			0.0f, 4.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);

		const char* const previews[] = { "Original sky", "Diffuse irradiance", "GGX prefilter" };
		ImGui::Combo("Sky preview", &scene.skyPreview, previews, 3);
		if (scene.skyPreview == 2) {
			ImGui::SliderFloat("Prefilter mip", &scene.prefilterMip,
				0.0f, 4.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
			ImGui::Text("Roughness %.3f", scene.prefilterMip / 4.0f);
		}

		ImGui::SeparatorText("Lights");
		ImGui::Checkbox("Directional light", &scene.directionalEnabled);
		ImGui::SliderFloat("Sun strength", &scene.directional.strength,
			0.0f, 10.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
		ImGui::Checkbox("Flashlight", &scene.flashlightEnabled);

		ImGui::SeparatorText("Presentation");
		constexpr auto clamp = ImGuiSliderFlags_AlwaysClamp;
		float filtering = rm.anisotropy();
		if (rm.maxAnisotropy() > 1.0f) {
			if (ImGui::SliderFloat("Anisotropy", &filtering, 1, rm.maxAnisotropy(), "%.0fx", clamp))
				rm.setAnisotropy(filtering);
		} else {
			ImGui::TextDisabled("Anisotropy unavailable");
		}
		ImGui::SliderFloat("Exposure", &scene.exposure, 0.1f, 4.0f, "%.2f", clamp);
		bool filmic = scene.color.toneMapper == mage::ToneMapper::Filmic;
		if (ImGui::Checkbox("Filmic tone mapping", &filmic))
			scene.color.toneMapper = filmic ? mage::ToneMapper::Filmic : mage::ToneMapper::Reinhard;
		if (ImGui::TreeNode("Color grading")) {
			ImGui::SliderFloat3("RGB gain", glm::value_ptr(scene.color.gain), 0, 2, "%.2f", clamp);
			ImGui::SliderFloat("Contrast", &scene.color.contrast, 0, 2, "%.2f", clamp);
			ImGui::SliderFloat("Saturation", &scene.color.saturation, 0, 2, "%.2f", clamp);
			if (ImGui::Button("Neutral grade")) scene.color = mage::ColorSettings{ scene.color.toneMapper };
			ImGui::TreePop();
		}
		ImGui::Checkbox("Fog", &scene.fogEnabled);
		if (scene.fogEnabled) {
			ImGui::ColorEdit3("Fog color (linear)", glm::value_ptr(scene.fog.color), ImGuiColorEditFlags_NoInputs);
			ImGui::SliderFloat("Density", &scene.fog.density, 0, 0.3f, "%.4f", clamp);
			ImGui::SliderFloat("Fog start", &scene.fog.start, 0, 100, "%.2f", clamp);
			ImGui::SliderFloat("Base height", &scene.fog.baseHeight, -20, 20, "%.2f", clamp);
			ImGui::SliderFloat("Height falloff", &scene.fog.heightFalloff, 0, 3, "%.3f", clamp);
			ImGui::TextDisabled("Zero falloff gives uniform distance fog");
		}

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

	const glm::vec3 sunDirection = glm::normalize(glm::vec3(0.49f, 0.79f, 0.35f));

	const auto root = Paths::executableDirectory();
	const auto panorama = root / "assets" / "environments" / "workshop.hdr";

	CubemapHandle skybox;

	try {
		if (std::filesystem::exists(panorama)) {
			const auto hdr = ImageLoader::loadHDR(panorama);
			skybox = renderer.resources().createHdrCubemap(hdr, 512);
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
			skybox = renderer.resources().createCubemap(skyData);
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

	const auto irradiance = renderer.resources().createIrradianceCubemap(skybox);
	if (!irradiance.valid()) {
		Log::error("Diffuse IBL bake failed");
		return -1;
	}
	Log::info("Diffuse IBL ready: six 32 x 32 faces");

	const auto prefiltered = renderer.resources().createPrefilteredCubemap(skybox);
	if (!prefiltered.valid()) {
		Log::error("Specular environment prefilter failed");
		return -1;
	}
	Log::info("GGX prefilter ready: five levels, 128 to 8 pixels per face");

	const auto shaderDir = root / "shaders";

	const auto shader = renderer.resources().createShader(shaderDir / "pbr.vert", shaderDir / "pbr.frag");

	if (!shader.valid()) {
		Log::error("Failed to create PBR shader");
		return -1;
	}

	Scene scene;

	scene.sphereMesh = renderer.resources().createMesh(MeshBuilder::makeSphere());
	if (!scene.sphereMesh.valid()) {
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

			LabSphere sphere{};
			sphere.material = renderer.resources().createMaterial(desc);
			if (!sphere.material.valid()) {
				Log::error("Failed to create sphere material at ", row, ", ", column);
				return -1;
			}

			const float x = (static_cast<float>(column) - 2.0f) * spacing;
			const float y = 0.8f + (2.0f - static_cast<float>(row)) * spacing;
			sphere.transform.setPosition(glm::vec3(x, y, -1.6f));
			sphere.transform.setScale(glm::vec3(0.44f));
			scene.spheres.push_back(sphere);
		}
	}

	const auto modelDir = root / "assets" / "models";
	try {
		scene.floor = renderer.resources().createModel(GltfLoader::load(modelDir / "floor" / "floor.gltf"), shader);
		scene.helmet = renderer.resources().createModel(GltfLoader::load(modelDir / "SciFiHelmet.glb"), shader);
		scene.vase = renderer.resources().createModel(GltfLoader::load(modelDir / "GlassVaseFlowers_single.glb"), shader);
		scene.wizard = renderer.resources().createModel(
			GltfLoader::load(modelDir / "Mage.glb"), shader);
		if (!scene.wizard.valid()) {
			Log::error("Mage upload failed");
			return -1;
		}
	}
	catch (const std::exception& e) {
		Log::error("Model scene load failed: ", e.what());
		return -1;
	}
	if (!scene.floor.valid() || !scene.helmet.valid() || !scene.vase.valid()) {
		Log::error("Model scene upload failed");
		return -1;
	}

#ifndef NDEBUG
	// Exercise the same public walk a scene importer can use. Nothing is retained.
	const auto& resources = renderer.resources();
	for (auto model : { scene.floor, scene.helmet, scene.vase }) {
		const auto* nodes = resources.modelNodes(model);
		if (!nodes || nodes->empty()) return -1;
		std::size_t draws = 0;
		for (std::size_t i = 0; i < nodes->size(); ++i) {
			const auto& node = (*nodes)[i];
			if (node.parent && *node.parent >= i) return -1;
			if (!node.mesh) continue;
			const auto* parts = resources.meshPrimitives(model, *node.mesh);
			if (!parts) return -1;
			for (const auto& part : *parts) {
				if (!resources.isAlive(part.mesh) || !resources.isMaterialReady(part.material))
					return -1;
				++draws;
			}
		}
		if (draws == 0) return -1;
		Log::info("Model nodes = ", nodes->size(), ", drawable primitives = ", draws);
	}
#endif

	collectMaterials(scene, renderer.resources());
	scene.directional.type = LightType::Directional;
	scene.directional.rayDirection = -sunDirection;
	scene.directional.tint = color::srgbToLinear(glm::vec3(1.0f, 0.95f, 0.88f));
	scene.directional.strength = 3.0f;
	scene.directional.castsShadows = true;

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

				const int previousScene = scene.selection;
				const bool previousFar = scene.farTest;
				drawDiagnosticsPanel(frameTiming, previousStats, uiMode, scene, renderer.resources());
				scene.directional.castsShadows = scene.shadows[scene.selection];
				auto settings = renderer.getShadowSettings();
				settings.boxSize = scene.boxSize;
				if (!renderer.setShadowSettings(settings)) {
					scene.boxSize = renderer.getShadowSettings().boxSize;
				}
				if (previousScene != scene.selection || previousFar != scene.farTest) {
					const bool models = scene.selection == 1;
					camera = Camera(models ? modelOffset(scene) + glm::vec3(0.0f, 1.55f, 3.45f)
						: glm::vec3(0.0f, 0.8f, 5.5f));
					if (scene.selection == 2) camera = Camera(glm::vec3(0, 1.2f, 5.4f));
					if (models) {
						camera.setRotation(glm::angleAxis(glm::radians(-14.0f),
							glm::vec3(1.0f, 0.0f, 0.0f)));
					}
				}
		},

		[&](FramebufferSize size) {
			// Keep the original camera, lighting and statistics code in this lambda.
			const auto drawImage = [&](int width, int height) -> bool {
				renderer.onResize(width, height);
				const float aspect = static_cast<float>(width) / static_cast<float>(height);

				RenderView view;

				view.view = camera.getViewMatrix();
				view.projection = camera.getProjectionMatrix(aspect);
				view.position = camera.getPosition();

				view.nearPlane = camera.getNearPlane();
				view.farPlane = camera.getFarPlane();

				view.timeSeconds = elapsedTime;
				view.exposure = scene.exposure;
				view.color = scene.color;
				if (scene.fogEnabled) view.fog = scene.fog;
				view.specularIblStrength = scene.specularIblStrength;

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
					return false;
				}

				if (scene.flashlightEnabled) {
					scene.flashlight.position = camera.getPosition();

					scene.flashlight.rayDirection = camera.getFront();
				}

				if (!submitScene(scene, view, renderer)) {
					Log::error("Scene submission or rendering failed");
					return false;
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

				return true;
				};

			if (!renderer.setTextureOutput(scene.viewport)) {
				app.getWindow().requestClose();
			}
			else if (!scene.viewport) {
				drawImage(size.width, size.height);
			}
			else {
				ImGui::SetNextWindowSize(ImVec2(720, 480), ImGuiCond_FirstUseEver);
				if (ImGui::Begin("Viewport")) {
					const ImVec2 area = ImGui::GetContentRegionAvail();
					const auto scale = ImGui::GetIO().DisplayFramebufferScale;
					const int w = static_cast<int>(std::round(area.x * scale.x));
					const int h = static_cast<int>(std::round(area.y * scale.y));
					if (w > 0 && h > 0 && drawImage(w, h)) {
						const auto id = renderer.outputTextureId();
						if (id) ImGui::Image(static_cast<ImTextureID>(id), area,
							ImVec2(0, 1), ImVec2(1, 0));
					}
				}
				ImGui::End();
			}
			renderer.prepareWindowForUi(size.width, size.height);
			
			imgui.endFrame();

			if (!debugOutputEnabled) {
				gfx::checkErrors("Renderer preview frame");
			}
		}
	);
}