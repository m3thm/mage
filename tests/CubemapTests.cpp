#include <mage/assets/CubemapLoader.h>
#include <mage/core/CubemapData.h>
#include <mage/core/Handle.h>
#include <mage/gfx/GpuCubemap.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <type_traits>

namespace {

    using namespace mage;

    TextureData makeSolidTexture(
        int width,
        int height,
        std::array<std::uint8_t, 4> rgba,
        TextureEncoding encoding = TextureEncoding::Linear
    ) {
        TextureData texture;
        texture.width = width;
        texture.height = height;
        texture.encoding = encoding;

        const std::size_t byteCount = TextureData::byteCountFor(width, height);

        texture.pixels.resize(byteCount);

        for (std::size_t i = 0; i < byteCount; i += 4) {
            texture.pixels[i] = rgba[0];
            texture.pixels[i + 1] = rgba[1];
            texture.pixels[i + 2] = rgba[2];
            texture.pixels[i + 3] = rgba[3];
        }

        return texture;
    }

    CubemapData makeSolidCubemap(
        int size,
        TextureEncoding encoding = TextureEncoding::Linear
    ) {
        CubemapData cubemap;

        for (std::size_t i = 0; i < cubemap.faces.size(); ++i) {
            cubemap.faces[i] = makeSolidTexture(
                size,
                size,
                {
                    static_cast<std::uint8_t>(10 + i),
                    20,
                    30,
                    255
                },
                encoding
            );
        }

        return cubemap;
    }

    struct TempDirectory {
        std::filesystem::path path;

        TempDirectory() {
            const auto tick = std::chrono::steady_clock::now().time_since_epoch().count();
            path = std::filesystem::temp_directory_path() /
                ("mage_cubemap_tests_" + std::to_string(tick));
            std::filesystem::create_directories(path);
        }

        ~TempDirectory() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }

        TempDirectory(const TempDirectory&) = delete;
        TempDirectory& operator=(const TempDirectory&) = delete;
    };

    void writePatternPPM(
        const std::filesystem::path& path,
        std::array<std::uint8_t, 3> topColor
    ) {
        std::ofstream output(path, std::ios::binary);

        if (!output) {
            throw std::runtime_error("Cannot create test PPM");
        }

        output << "P6\n2 2\n255\n";

        const std::array<std::uint8_t, 12> rgb = {
            topColor[0], topColor[1], topColor[2],
            topColor[0], topColor[1], topColor[2],
            0, 0, 255,
            0, 0, 255
        };

        output.write(
            reinterpret_cast<const char*>(rgb.data()),
            static_cast<std::streamsize>(rgb.size())
        );
    }

    void writeSolidPPM(const std::filesystem::path& path, int width, int height) {
        std::ofstream output(path, std::ios::binary);

        if (!output) {
            throw std::runtime_error("Cannot create test PPM");
        }

        output << "P6\n" << width << ' ' << height << "\n255\n";

        const std::array<std::uint8_t, 3> rgb = { 80, 160, 240 };

        for (int i = 0; i < width * height; ++i) {
            output.write(
                reinterpret_cast<const char*>(rgb.data()),
                static_cast<std::streamsize>(rgb.size())
            );
        }
    }

    bool hasRgbaAt(
        const TextureData& texture,
        std::size_t pixelIndex,
        std::uint8_t r,
        std::uint8_t g,
        std::uint8_t b,
        std::uint8_t a
    ) {
        const std::size_t offset = pixelIndex * 4;

        if (offset + 4 > texture.pixels.size()) {
            return false;
        }

        return texture.pixels[offset] == r &&
            texture.pixels[offset + 1] == g &&
            texture.pixels[offset + 2] == b &&
            texture.pixels[offset + 3] == a;
    }

}

int main() {
    using namespace mage;

    static_assert(!std::is_copy_constructible_v<GpuCubemap>);
    static_assert(!std::is_copy_assignable_v<GpuCubemap>);
    static_assert(std::is_nothrow_move_constructible_v<GpuCubemap>);
    static_assert(std::is_nothrow_move_assignable_v<GpuCubemap>);
    static_assert(std::is_nothrow_destructible_v<GpuCubemap>);
    static_assert(!std::is_same_v<CubemapHandle, TextureHandle>);

    int failures = 0;

    const auto expect = [&failures](bool condition, const char* name) {
        if (!condition) {
            std::cerr << "FAILED: " << name << '\n';
            ++failures;
        }
        };

    const auto throwsRuntimeError = [](const auto& action) {
        try {
            action();
            return false;
        }
        catch (const std::runtime_error&) {
            return true;
        }
        };

    // Enum order must match OpenGL cubemap target order.
    expect(cubemapFaceIndex(CubemapFace::PositiveX) == 0, "PositiveX is index 0");
    expect(cubemapFaceIndex(CubemapFace::NegativeX) == 1, "NegativeX is index 1");
    expect(cubemapFaceIndex(CubemapFace::PositiveY) == 2, "PositiveY is index 2");
    expect(cubemapFaceIndex(CubemapFace::NegativeY) == 3, "NegativeY is index 3");
    expect(cubemapFaceIndex(CubemapFace::PositiveZ) == 4, "PositiveZ is index 4");
    expect(cubemapFaceIndex(CubemapFace::NegativeZ) == 5, "NegativeZ is index 5");
    expect(cubemapFaceIndex(CubemapFace::Count) == 6, "Cubemap has six faces");

    // Defaults and a valid cubemap.
    CubemapData empty;

    expect(!empty.isValid(), "Default cubemap is invalid");
    expect(empty.faceSize() == 0, "Invalid cubemap has zero face size");

    CubemapData cubemap = makeSolidCubemap(2);

    expect(cubemap.isValid(), "Valid square cubemap is accepted");
    expect(cubemap.faceSize() == 2, "Valid cubemap reports face size");
    expect(cubemap.encoding() == TextureEncoding::Linear, "Linear cubemap encoding is preserved");

    for (std::size_t i = 0; i < cubemap.faces.size(); ++i) {
        const CubemapFace face = static_cast<CubemapFace>(i);
        const TextureData& faceData = cubemap.face(face);

        expect(faceData.width == 2 && faceData.height == 2, "Face keeps square dimensions");
        expect(
            hasRgbaAt(faceData, 0, static_cast<std::uint8_t>(10 + i), 20, 30, 255),
            "Face accessor preserves face index order"
        );
    }

    CubemapData srgbCubemap = makeSolidCubemap(2, TextureEncoding::SRGB);
    expect(srgbCubemap.isValid(), "Valid sRGB cubemap is accepted");
    expect(srgbCubemap.encoding() == TextureEncoding::SRGB, "sRGB cubemap encoding is preserved");

    expect(makeSolidCubemap(1).isValid(), "1x1 cubemap is accepted");
    expect(makeSolidCubemap(3).isValid(), "Non-power-of-two cubemap is accepted");

    CubemapHandle emptyHandle;
    expect(!emptyHandle.valid(), "Default cubemap handle is invalid");

    GpuCubemap defaultGpuCubemap;
    expect(!defaultGpuCubemap.isValid(), "Default GPU cubemap is invalid");
    expect(defaultGpuCubemap.getFaceSize() == 0, "Invalid GPU cubemap has zero face size");
    expect(
        defaultGpuCubemap.getEncoding() == TextureEncoding::Linear,
        "Invalid GPU cubemap reports linear encoding fallback"
    );

    // Validation failures.
    for (std::size_t i = 0; i < cubemap.faces.size(); ++i) {
        CubemapData malformed = makeSolidCubemap(2);
        malformed.faces[i].pixels.pop_back();

        expect(!malformed.isValid(), "Truncated face payload is rejected");
        expect(malformed.faceSize() == 0, "Malformed cubemap reports zero face size");
    }

    CubemapData missingFace = makeSolidCubemap(2);
    missingFace.faces[cubemapFaceIndex(CubemapFace::NegativeY)] = TextureData{};
    expect(!missingFace.isValid(), "Missing face is rejected");

    CubemapData nonSquare = makeSolidCubemap(2);
    nonSquare.faces[cubemapFaceIndex(CubemapFace::PositiveY)] =
        makeSolidTexture(2, 1, { 1, 2, 3, 255 });
    expect(!nonSquare.isValid(), "Non-square face is rejected");

    CubemapData mismatchedSizes = makeSolidCubemap(2);
    mismatchedSizes.faces[cubemapFaceIndex(CubemapFace::NegativeZ)] =
        makeSolidTexture(1, 1, { 1, 2, 3, 255 });
    expect(!mismatchedSizes.isValid(), "Mismatched face sizes are rejected");

    CubemapData mixedEncoding = makeSolidCubemap(2, TextureEncoding::SRGB);
    mixedEncoding.faces[cubemapFaceIndex(CubemapFace::PositiveZ)] =
        makeSolidTexture(2, 2, { 1, 2, 3, 255 }, TextureEncoding::Linear);
    expect(!mixedEncoding.isValid(), "Mixed face encodings are rejected");

    CubemapData unsupportedEncoding = makeSolidCubemap(2);
    unsupportedEncoding.faces[cubemapFaceIndex(CubemapFace::NegativeX)].encoding = static_cast<TextureEncoding>(99);
    expect(!unsupportedEncoding.isValid(), "Unsupported face encoding is rejected");

    // CPU loader: generated PPM files verify path order, row order and validation.
    TempDirectory temp;

    CubemapLoader::FacePaths patternPaths{};

    for (std::size_t i = 0; i < patternPaths.size(); ++i) {
        patternPaths[i] = temp.path / ("pattern_" + std::to_string(i) + ".ppm");
        writePatternPPM(patternPaths[i],
            { static_cast<std::uint8_t>(10 + i), 20, 30 }
        );
    }

    CubemapData topFirst = CubemapLoader::loadRGBA8(patternPaths, TextureEncoding::Linear, ImageLoader::RowOrder::TopFirst);

    expect(topFirst.isValid(), "TopFirst loader result is valid");
    expect(topFirst.faceSize() == 2, "TopFirst loader preserves face size");
    expect(topFirst.encoding() == TextureEncoding::Linear, "TopFirst loader preserves encoding");

    for (std::size_t i = 0; i < topFirst.faces.size(); ++i) {
        const TextureData& faceData = topFirst.faces[i];

        expect(hasRgbaAt(faceData, 0, static_cast<std::uint8_t>(10 + i), 20, 30, 255), "Loader preserves +X/-X/+Y/-Y/+Z/-Z path order");
        expect(hasRgbaAt(faceData, 1, static_cast<std::uint8_t>(10 + i), 20, 30, 255), "TopFirst keeps the top row at texture row 0");
        expect(hasRgbaAt(faceData, 2, 0, 0, 255, 255), "TopFirst keeps the bottom row at texture row 1");
    }

    CubemapData bottomFirst = CubemapLoader::loadRGBA8(patternPaths, TextureEncoding::SRGB, ImageLoader::RowOrder::BottomFirst);

    expect(bottomFirst.isValid(), "BottomFirst loader result is valid");
    expect(bottomFirst.encoding() == TextureEncoding::SRGB, "BottomFirst loader preserves sRGB tag");

    for (std::size_t i = 0; i < bottomFirst.faces.size(); ++i) {
        const TextureData& faceData = bottomFirst.faces[i];

        expect(hasRgbaAt(faceData, 0, 0, 0, 255, 255), "BottomFirst moves the bottom row to texture row 0");
        expect(hasRgbaAt(faceData, 2, static_cast<std::uint8_t>(10 + i), 20, 30, 255), "BottomFirst preserves face order after flipping rows");
    }

    CubemapLoader::FacePaths mismatchedPaths = patternPaths;
    const std::filesystem::path largePath = temp.path / "large.ppm";
    writeSolidPPM(largePath, 3, 3);
    mismatchedPaths[cubemapFaceIndex(CubemapFace::NegativeY)] = largePath;

    expect(
        throwsRuntimeError([&] {
            (void)CubemapLoader::loadRGBA8(mismatchedPaths, TextureEncoding::Linear, ImageLoader::RowOrder::TopFirst);
            }),
        "Loader rejects mismatched face sizes"
    );

    CubemapLoader::FacePaths nonSquarePaths = patternPaths;
    const std::filesystem::path stripPath = temp.path / "strip.ppm";
    writeSolidPPM(stripPath, 2, 1);
    nonSquarePaths[cubemapFaceIndex(CubemapFace::PositiveX)] = stripPath;

    expect(
        throwsRuntimeError([&] {
            (void)CubemapLoader::loadRGBA8(nonSquarePaths, TextureEncoding::Linear, ImageLoader::RowOrder::TopFirst);
            }),
        "Loader rejects a non-square face"
    );

    CubemapLoader::FacePaths missingPaths{};

    for (std::size_t i = 0; i < missingPaths.size(); ++i) {
        missingPaths[i] = temp.path / ("missing_" + std::to_string(i) + ".ppm");
    }

    expect(
        throwsRuntimeError([&] {
            (void)CubemapLoader::loadRGBA8(missingPaths, TextureEncoding::Linear, ImageLoader::RowOrder::TopFirst);
            }),
        "Loader reports missing face files"
    );

    std::cout << "Failures: " << failures << '\n';

    return failures == 0 ? 0 : 1;
}