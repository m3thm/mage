#pragma once
#include <mage/core/Log.h>
#include <mage/render/UniformData.h>
#include <glm/glm.hpp>
#include <cmath>
#include <string>
#include <utility>

namespace mage {
    namespace {
        mage::Float4 packVector(const glm::vec4& value) {
            return { value.x, value.y, value.z, value.w };
        }

        std::string withFeatures(std::string source, bool normalMapped, bool alphaTested) {
            const auto first = source.find_first_not_of(" \r\n\t");
            const auto end = source.find('\n', first);
            if (end == std::string::npos || source.compare(first, 8, "#version") != 0) {
                Log::error("Shader variants require a leading #version line");
                return {};
            }
            if (normalMapped) {
                source.insert(end + 1, "#define HAS_NORMAL_MAP 1\n");
            }
            if (alphaTested) {
                source.insert(end + 1, "#define ALPHA_TEST 1\n");
            }
            return source;
        }

        inline bool isFiniteVector(const glm::vec4& value) noexcept {
            return std::isfinite(value.x) &&
                std::isfinite(value.y) &&
                std::isfinite(value.z) &&
                std::isfinite(value.w);
        }

        template <typename Function>
        class ScopeExit {
        public:
            explicit ScopeExit(Function function)
                : m_Function(std::move(function)) {}

            ~ScopeExit() {
                if (m_Active) {
                    m_Function();
                }
            }

            ScopeExit(const ScopeExit&) = delete;
            ScopeExit& operator=(const ScopeExit&) = delete;

            void dismiss() noexcept {
                m_Active = false;
            }

        private:
            Function m_Function;
            bool m_Active = true;
        };

        template <typename Function>
        ScopeExit<Function> makeScopeExit(Function function) {
            return ScopeExit<Function>(std::move(function));
        }
    }
}