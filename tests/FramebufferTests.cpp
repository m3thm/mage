#include <mage/gfx/Framebuffer.h>

#include <iostream>
#include <type_traits>
#include <utility>

int main() {
    using namespace mage::gfx;

    static_assert(!std::is_copy_constructible_v<Framebuffer>);
    static_assert(!std::is_copy_assignable_v<Framebuffer>);
    static_assert(std::is_nothrow_move_constructible_v<Framebuffer>);
    static_assert(std::is_nothrow_move_assignable_v<Framebuffer>);

    int failures = 0;

    const auto expect = [&failures](bool condition, const char* name) {
        if (!condition) {
            std::cerr << "FAILED: " << name << '\n';
            ++failures;
        }
    };

    Framebuffer framebuffer;

    expect(!framebuffer.isValid(), "Default framebuffer wrapper is invalid");
    expect(framebuffer.getWidth() == 0 && framebuffer.getHeight() == 0, "Default dimensions are zero");

    expect(!framebuffer.create({ 0, 100 }), "Zero width rejected");
    expect(!framebuffer.create({ 100, 0 }), "Zero height rejected");
    expect(!framebuffer.create({ -1, 100 }), "Negative width rejected");
    expect(!framebuffer.create({ 100, -1 }), "Negative height rejected");
    expect(!framebuffer.isValid(), "Failed creation leaves wrapper invalid");

    FramebufferDesc defaults{};

    expect(defaults.width == 0 && defaults.height == 0, "Default framebuffer descriptor dimensions are zero");
    expect(defaults.samples == 1, "Default framebuffer descriptor is single-sampled");
    expect(defaults.layout == FramebufferLayout::ColorAndDepth, "Default framebuffer layout has colour and depth");

    expect(!framebuffer.create({ 100, 100, 0 }), "Zero sample count rejected");
    expect(!framebuffer.create({ 100, 100, -1 }), "Negative sample count rejected");
    expect(!framebuffer.isValid(), "Failed sample-count creation leaves wrapper invalid");
    expect(framebuffer.getSampleCount() == 0, "Invalid wrapper reports zero samples");

    expect(
        !framebuffer.create({ 100, 100, 4, FramebufferLayout::DepthOnly }),
        "Multisampled depth-only framebuffer rejected"
    );
    expect(!framebuffer.isValid(), "Failed depth-only creation leaves wrapper invalid");
    expect(!framebuffer.isDepthOnly(), "Invalid wrapper is not depth-only");

    Framebuffer moved(std::move(framebuffer));

    expect(!moved.isValid(), "Moving an invalid wrapper stays invalid");
    expect(!framebuffer.isValid(), "Moved-from wrapper stays invalid");

    framebuffer = std::move(moved);

    expect(!framebuffer.isValid(), "Move assignment of invalid wrapper stays invalid");

    std::cout << "Failures: " << failures << '\n';

    return failures == 0 ? 0 : 1;
}