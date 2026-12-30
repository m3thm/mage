#include <mage/core/Window.h>
#include <mage/core/MeshBuilder.h>
#include <mage/gfx/Context.h>
#include <mage/gfx/EnvironmentBaker.h>
#include <mage/render/Renderer.h>
#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <vector>
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
    void check(bool ok, const char* message) {
        if (!ok) throw std::runtime_error(message);
    }

    // One bright source should produce a smooth cosine lobe. Across a 32px
    // cube face adjacent normals differ by at most 2/32 radians.
    void testBrightSource() {
        using namespace mage;
        using namespace mage::gfx;
        GlState state;
        state.setSeamlessCubemaps(true);
        HdrImageData sky{ 512, 256, std::vector<float>(512 * 256 * 3, 0.0f) };
        for (int y = 63; y <= 64; ++y) {
            for (int x = 291; x <= 292; ++x) sky.rgb[3 * (512 * y + x)] = 30000.0f;
        }
        auto source = EnvironmentBaker::capture(sky, 256, state);
        auto diffuse = EnvironmentBaker::irradiance(source, state);
        check(diffuse.isValid() && diffuse.getFaceSize() == 32, "bright source bake");
        diffuse.bindToUnit(0);
        float peak = 0, step = 0;
        std::array<float, 32 * 32> red{};
        for (int face = 0; face < 6; ++face) {
            glGetTexImage(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, 0, GL_RED, GL_FLOAT, red.data());
            for (int i = 0; i < 32 * 32; ++i) {
                check(std::isfinite(red[i]), "nonfinite irradiance");
                peak = std::max(peak, red[i]);
                if (i % 32) step = std::max(step, std::abs(red[i] - red[i - 1]));
                if (i >= 32) step = std::max(step, std::abs(red[i] - red[i - 32]));
            }
        }
        check(peak > 0 && step < 0.08f * peak, "ripple in diffuse convolution");
    }

    void testLighting() {
        using namespace mage;
        Renderer renderer;
        check(renderer.init(), "renderer init");
        renderer.onResize(33, 33);
        check(renderer.setTextureOutput(true), "texture output");
        auto& rm = renderer.resources();
        const auto unlit = rm.createShader("shaders/unlit.vert", "shaders/unlit.frag");
        const auto pbr = rm.createShader("shaders/pbr.vert", "shaders/pbr.frag");
        check(unlit.valid() && pbr.valid(), "shader interfaces");
        const auto quad = rm.createMesh(MeshBuilder::makeQuad());
        MaterialDesc desc{};
        desc.shader = unlit;
        desc.params.baseColor = { 1, 0, 0, 1 };
        const auto red = rm.createMaterial(desc);
        check(red.valid() && quad.valid(), "unlit quad");
        check(rm.setAnisotropy(1) && rm.anisotropy() == 1, "disable filtering");
        check(rm.setAnisotropy(1000) && rm.anisotropy() == rm.maxAnisotropy(), "filter limit");

        RenderView view;
        view.position = { 0, 0, 2 };
        view.view = glm::translate(glm::mat4(1), -view.position);
        view.projection = glm::ortho(-1.f, 1.f, -1.f, 1.f, 0.05f, 10.f);
        const auto render = [&](MaterialHandle material) {
            check(renderer.beginFrame(view), "begin frame");
            check(renderer.submit({ quad, material }), "submit");
            check(renderer.endFrame(), "end frame");
            std::array<unsigned char, 33 * 33 * 4> pixels{};
            glBindTexture(GL_TEXTURE_2D, renderer.outputTextureId());
            glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            glBindTexture(GL_TEXTURE_2D, 0);
            check(glGetError() == GL_NO_ERROR, "OpenGL error");
            const auto* p = pixels.data() + 4 * (16 * 33 + 16);
            return glm::ivec3(p[0], p[1], p[2]);
        };

        const auto original = render(red);
        check(std::abs(original.r - 188) <= 1 && original.g == 0, "Reinhard + sRGB");
        view.color.toneMapper = ToneMapper::Filmic;
        check(render(red).r > original.r, "filmic midtone");
        view.color.saturation = 0;
        const auto gray = render(red);
        check(gray.r == gray.g && gray.g == gray.b, "desaturation");
        view.color = {};
        view.color.gain.r = 0;
        check(render(red).r == 0, "gain");
        view.color.gain.r = 1;
        view.color.contrast = 0;
        check(std::abs(render(red).r - 118) <= 1, "contrast pivot");
        view.color = {};
        view.fog.color = { 0, 0, 1 };
        view.fog.density = std::log(2.0f);
        view.fog.start = 1;
        const auto fogged = render(red);
        check(std::abs(fogged.r - fogged.b) <= 1 && fogged.b > 140, "half visibility at one unit");
        view.fog.heightFalloff = 2;
        view.fog.baseHeight = -1;
        check(render(red).b < fogged.b, "height attenuation");
        view.fog.start = 3;
        check(render(red) == original, "clear before fog start");

        // A constant panorama must stay constant through both convolutions.
        HdrImageData sky{ 128, 64, std::vector<float>(128 * 64 * 3, 1.0f) };
        const auto source = rm.createHdrCubemap(sky, 64);
        view.irradiance = rm.createIrradianceCubemap(source);
        view.prefiltered = rm.createPrefilteredCubemap(source);
        check(view.irradiance.valid() && view.prefiltered.valid(), "IBL bake");
        desc.shader = pbr;
        desc.params.baseColor = glm::vec4(1);
        const auto white = rm.createMaterial(desc);
        view.specularIblStrength = 0;
        const auto diffuse = render(white);
        check(std::abs(diffuse.r - 186) <= 2, "constant diffuse irradiance");
        view.diffuseIblStrength = 0;
        check(render(white).r == 0, "IBL off");
        view.specularIblStrength = 1;
        check(render(white).r > 30, "independent specular IBL");
        view.fog.start = 0;
        view.fog.heightFalloff = 0;
        check(render(white).b > 150, "PBR fog");
    }
}

int main() {
    try {
        mage::Window window({ 64, 64, "Mage lighting tests", false });
        check(window.isValid() && mage::gfx::initializeOpenGL(mage::Window::getProcAddress), "GL context");
        testBrightSource();
        testLighting();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
