#include <mage/assets/ImageLoader.h>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
    void require(bool condition, const char* message) {
        if (!condition) throw std::runtime_error(message);
    }

    void writeFixture(const std::filesystem::path& path, int width) {
        std::ofstream out(path, std::ios::binary);
        out << "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 2 +X " << width << "\n";
        const unsigned char rows[2][4] = {
            { 128, 0, 0, 131 },{ 0, 0, 128, 130 }
        };
        for (const auto& pixel : rows) {
            for (int x = 0; x < width; ++x) {
                out.write(reinterpret_cast<const char*>(pixel), 4);
            }
        }
        out.close();
        require(out.good(), "Cannot write HDR fixture");
    }

    bool rejected(const std::filesystem::path& path) {
        try {
            (void)mage::ImageLoader::loadHDR(path);
            return false;
        }
        catch (const std::runtime_error&) {
            return true;
        }
    }
}

int main() {
    const std::filesystem::path path = "mage_11_3_test_fixture.hdr";
    if (std::filesystem::exists(path)) {
        std::cerr << "Fixture path already exists. Use an empty test directory.\n";
        return 1;
    }
    int result = 0;
    try {
        writeFixture(path, 4);
        const auto image = mage::ImageLoader::loadHDR(path);
        require(image.isValid() && image.width == 4 && image.height == 2,
            "Invalid decoded shape");
        require(std::abs(image.rgb[0] - 4.0f) < 0.02f &&
            std::abs(image.rgb[14] - 2.0f) < 0.02f,
            "HDR range or row order lost");
        require(!mage::HdrImageData::validSize(16384, 8192), "Size limit missing");
        writeFixture(path, 3);
        require(rejected(path), "Accepted wrong aspect ratio");
        {
            std::ofstream out(path, std::ios::binary);
            out << "ordinary text";
        }
        require(rejected(path), "Accepted non-HDR file");
    }
    catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        result = 1;
    }
    std::filesystem::remove(path);
    return result;
}