#pragma once
#include <mage/render/Material.h>
#include <mage/core/ResourcePool.h>
#include <cmath>
#include <optional>
#include <utility>

namespace mage::material_edit {
    inline bool valid(const MaterialDesc& d) noexcept {
        const auto& p = d.params;
        const auto& s = d.state;
        const auto unit = [](float x) { return x >= 0.0f && x <= 1.0f; };
        for (int i = 0; i < 4; ++i) {
            if (!std::isfinite(p.baseColor[i]) || !std::isfinite(p.emissive[i]))
                return false;
        }
        if (!d.shader.valid() || !unit(p.metallic) || !unit(p.roughness) ||
            !unit(p.occlusionStrength) || !std::isfinite(p.normalScale) ||
            !std::isfinite(p.alphaCutoff) || p.alphaCutoff < 0.0f ||
            !std::isfinite(s.polygonOffsetFactor) || !std::isfinite(s.polygonOffsetUnits))
            return false;
        switch (s.blend) {
        case BlendMode::Opaque:
        case BlendMode::AlphaBlend: return true;
        case BlendMode::AlphaTest: return s.depthTest && s.depthWrite;
        default: return false;
        }
    }

    inline unsigned variant(const MaterialDesc& d, TextureHandle fallback,
        bool supportsNormals) noexcept {
        const auto n = d.textures[slotIndex(TextureSlot::Normal)];
        const bool mapped = supportsNormals && n.valid() && n != fallback;
        return (mapped ? 1u : 0u) | (d.state.blend == BlendMode::AlphaTest ? 2u : 0u);
    }

    template<class T>
    std::optional<MaterialDesc> read(const ResourcePool<T, MaterialTag>& pool,
        MaterialHandle handle) {
        const auto* slot = pool.get(handle);
        if (!slot) return std::nullopt;
        return slot->source;
    }

    template<class T, class Prepare>
    bool update(ResourcePool<T, MaterialTag>& pool, MaterialHandle handle,
        bool active, const MaterialDesc& d, Prepare prepare) {
        if (active || !pool.contains(handle)) return false;
        auto next = prepare(d);
        if (!next) return false;
        static_assert(std::is_nothrow_move_assignable_v<T>);
        *pool.get(handle) = std::move(*next);
        return true;
    }
}