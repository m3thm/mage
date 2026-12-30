#pragma once

#include <mage/core/Handle.h>

#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>
#include <cstddef>

namespace mage {

    template <typename T, typename Tag>
    class ResourcePool {
    private:
        static_assert(std::is_nothrow_move_constructible_v<T>);
        static_assert(std::is_nothrow_destructible_v<T>);

        static constexpr std::uint32_t NoSlot = std::numeric_limits<std::uint32_t>::max();

        struct Slot {
            std::optional<T> value;
            std::uint32_t generation = 1;
            std::uint32_t nextFree = NoSlot;
        };

        std::vector<Slot> m_Slots;
        std::uint32_t m_FreeHead = NoSlot;

    public:
        ResourcePool() = default;
        ResourcePool(const ResourcePool&) = delete;

        ResourcePool& operator=(const ResourcePool&) = delete;

        ResourcePool(ResourcePool&&) = delete;

        ResourcePool& operator=(ResourcePool&&) = delete;

        Handle<Tag> add(T&& value) {
            if (m_FreeHead != NoSlot) {
                const auto index = m_FreeHead;

                auto& slot = m_Slots[index];

                slot.value.emplace(std::move(value));

                m_FreeHead = slot.nextFree;
                slot.nextFree = NoSlot;

                return { index, slot.generation };
            }

            if (m_Slots.size() >= NoSlot) {
                throw std::length_error("Resource pool has no available indices");
            }

            const auto index = static_cast<std::uint32_t>(m_Slots.size());

            m_Slots.emplace_back();

            auto& slot = m_Slots.back();

            slot.value.emplace(std::move(value));

            return { index, slot.generation };
        }

        bool contains(Handle<Tag> handle) const noexcept {
            if (!handle.valid() || handle.index >= m_Slots.size()) {
                return false;
            }

            const auto& slot = m_Slots[handle.index];

            return slot.generation == handle.generation && slot.value.has_value();
        }

        T* get(Handle<Tag> handle) noexcept {
            return contains(handle) ? std::addressof(*m_Slots[handle.index].value) : nullptr;
        }

        const T* get(Handle<Tag> handle) const noexcept {
            return contains(handle) ? std::addressof(*m_Slots[handle.index].value) : nullptr;
        }

        void remove(Handle<Tag> handle) noexcept {
            if (!contains(handle)) {
                return;
            }

            auto& slot = m_Slots[handle.index];

            slot.value.reset();

            if (slot.generation == std::numeric_limits<std::uint32_t>::max()) {
                return;
            }

            ++slot.generation;

            slot.nextFree = m_FreeHead;
            m_FreeHead = handle.index;
        }

        // Visitors may edit values but must not add or remove slots.
        template<typename Visitor>
        void forEach(Visitor visit) {
            for (auto& slot : m_Slots) {
                if (slot.value) visit(*slot.value);
            }
        }

        void clear() noexcept {
            for (std::size_t i = 0; i < m_Slots.size(); ++i) {
                if (!m_Slots[i].value.has_value()) {
                    continue;
                }

                const Handle<Tag> handle { static_cast<std::uint32_t>(i), m_Slots[i].generation };

                remove(handle);
            }
        }
    };



}