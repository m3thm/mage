#include <mage/render/MaterialEdit.h>
#include <mage/render/ShadowMatrix.h>
#include <iostream>
#include <limits>

#define CHECK(expr) do { if (!(expr)) { std::cerr << "Failed line " << __LINE__ << " " #expr << '\n'; return 1; } } while (false)

int main() {
    using namespace mage;
    const glm::mat4 identity(1.0f);
    const glm::vec3 down(0, -1, 0);
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const auto matrix = [&](float x) {
        return directionalShadowMatrix({ x, 0, 0 }, identity, down, 16, 1024);
        };
    CHECK(!validShadowSize(nan) && !validShadowSize(0) && !validShadowSize(65));
    CHECK(!directionalShadowMatrix({}, identity, down, 16, 0));
    CHECK(!directionalShadowMatrix({}, identity, glm::vec3(0), 16, 1024));
    const float step = 16.0f / 1024.0f;
    auto a = matrix(0), b = matrix(0.4f * step), c = matrix(0.6f * step);
    auto farBox = matrix(100);
    CHECK(a && b && c && farBox);
    CHECK(*a == *b);
    CHECK(std::abs(std::abs((*c)[3].x - (*a)[3].x) - 2.0f / 1024.0f) < 1e-6f);
    const glm::vec4 focus(100, 0, -4, 1);
    CHECK(glm::length(glm::vec3(*farBox * focus)) < 1e-5f);
    CHECK(std::abs((*a * focus).x) > 1.0f);
    const auto turn = glm::lookAt(glm::vec3(0), glm::vec3(1, 0, 0), glm::vec3(0, 1, 0));
    auto rotated = directionalShadowMatrix(glm::vec3(0), turn, down, 16, 1024);
    CHECK(rotated && glm::length(glm::vec3(*rotated * glm::vec4(4, 0, 0, 1))) < 1e-5f);

    struct Slot { MaterialDesc source; unsigned key; };
    ResourcePool<Slot, MaterialTag> pool;
    MaterialDesc d{};
    d.shader = { 7, 1 };
    const TextureHandle fallback{ 1, 1 };
    const auto prepare = [&](const MaterialDesc& input) -> std::optional<Slot> {
        if (!material_edit::valid(input)) return std::nullopt;
        return Slot{ input, material_edit::variant(input, fallback, true) };
        };
    const auto h = pool.add(Slot{ d, 0 });
    auto copy = material_edit::read(pool, h);
    CHECK(copy);
    copy->params.metallic = 0.7f;
    CHECK(material_edit::read(pool, h)->params.metallic == 0.0f);
    const auto update = [&](const MaterialDesc& value) {
        return material_edit::update(pool, h, false, value, prepare);
        };
    CHECK(update(*copy));
    d = *material_edit::read(pool, h);
    CHECK(d.params.metallic == 0.7f && d.shader == copy->shader);
    const auto normal = slotIndex(TextureSlot::Normal);
    d.textures[normal] = { 2, 1 };
    CHECK(update(d) && pool.get(h)->key == 1);
    d.state.blend = BlendMode::AlphaTest;
    CHECK(update(d) && pool.get(h)->key == 3);
    CHECK(material_edit::read(pool, h)->shader == copy->shader);
    d.textures[normal] = fallback;
    CHECK(update(d) && pool.get(h)->key == 2);
    d.state.depthWrite = false;
    CHECK(!update(d));
    d.state.blend = BlendMode::AlphaBlend;
    CHECK(update(d) && pool.get(h)->key == 0);
    auto bad = d;
    bad.params.metallic = -1;
    CHECK(!update(bad));
    bad = d;
    bad.params.roughness = nan;
    CHECK(!update(bad));
    bad = d;
    bad.params.alphaCutoff = -1;
    CHECK(!update(bad));
    bad = d;
    bad.params.baseColor.r = nan;
    CHECK(!update(bad));
    d.params.metallic = 0.1f;
    CHECK(!material_edit::update(pool, h, true, d, prepare));
    CHECK(!material_edit::update(pool, h, false, d,
        [](const MaterialDesc&) { return std::optional<Slot>{}; }));
    CHECK(material_edit::read(pool, h)->params.metallic == 0.7f);
    pool.remove(h);
    const auto next = pool.add(Slot{ d, 0 });
    CHECK(next.index == h.index && next.generation != h.generation);
    CHECK(!material_edit::read(pool, h) && !update(d));
    CHECK(material_edit::read(pool, next)->params.metallic == 0.1f);
    return 0;
}