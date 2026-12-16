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
    };

    struct MeshTag;
    struct TextureTag;
    struct ShaderTag;
    struct MaterialTag;

    using MeshHandle = Handle<MeshTag>;
    using TextureHandle = Handle<TextureTag>;
    using ShaderHandle = Handle<ShaderTag>;
    using MaterialHandle = Handle<MaterialTag>;

    static_assert(sizeof(MeshHandle) == 8);
    static_assert(std::is_trivially_copyable_v<MeshHandle>);
    static_assert(!std::is_same_v<MeshHandle, TextureHandle>);

}