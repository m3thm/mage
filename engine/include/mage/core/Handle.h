#pragma once

#include <cstdint>
#include <type_traits>

namespace mage {

    template <typename Tag>
    struct Handle {
        std::uint32_t index = 0;
        std::uint32_t generation = 0;

        constexpr bool valid() const noexcept {
            return generation != 0;
        }

        constexpr bool operator==(const Handle& other) const noexcept {
            return index == other.index && generation == other.generation;
        }

        constexpr bool operator!=(const Handle& other) const noexcept {
            return !(*this == other);
        }
    };

    struct MeshTag;
    struct TextureTag;
    struct CubemapTag;
    struct ShaderTag;
    struct MaterialTag;
    struct ModelTag;

    using MeshHandle = Handle<MeshTag>;
    using TextureHandle = Handle<TextureTag>;
    using CubemapHandle = Handle<CubemapTag>;
    using ShaderHandle = Handle<ShaderTag>;
    using MaterialHandle = Handle<MaterialTag>;
    using ModelHandle = Handle<ModelTag>;

    static_assert(sizeof(MeshHandle) == 8);
    static_assert(std::is_trivially_copyable_v<MeshHandle>);
    static_assert(!std::is_same_v<MeshHandle, TextureHandle>);
    static_assert(!std::is_same_v<ModelHandle, MeshHandle>);

    static_assert(MeshHandle{ 3, 1 } == MeshHandle{ 3, 1 });
    static_assert(MeshHandle{ 3, 1 } != MeshHandle{ 4, 1 });
    static_assert(MeshHandle{ 3, 1 } != MeshHandle{ 3, 2 });
    static_assert(!MeshHandle{}.valid());
}