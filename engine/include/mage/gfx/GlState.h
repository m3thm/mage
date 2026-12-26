#pragma once

#include <mage/gfx/RenderState.h>

#include <cstddef>
#include <optional>

namespace mage::gfx {

    class GlState {
    public:
        void invalidate() noexcept;

        void apply(const RenderState& state);

        void setDepthWrite(bool enabled);
        void setDepthFunction(DepthFunction function);
        void setAlphaToCoverage(bool enabled);
        void setBlendMode(BlendMode mode);
        void setCullMode(CullMode mode);
        void setFrontFaceClockwise(bool clockwise);
        void setWireframe(bool enabled);
        void setSeamlessCubemaps(bool enabled);
        void setPolygonOffset(bool enabled, float factor, float units);

        void resetFrameStats() noexcept {
            m_Changes = 0;
        }

        std::size_t getChangeCount() const noexcept {
            return m_Changes;
        }

    private:
        struct PolygonOffsetState {
            bool enabled = false;
            float factor = 0.0f;
            float units = 0.0f;

            bool operator==(const PolygonOffsetState& other) const noexcept {
                return enabled == other.enabled &&
                    factor == other.factor &&
                    units == other.units;
            }
        };

        std::optional<bool> m_DepthTest;
        std::optional<bool> m_DepthWrite;
        std::optional<DepthFunction> m_DepthFunction;

        std::optional<bool> m_CullEnabled;
        std::optional<CullMode> m_CullFace;

        std::optional<bool> m_Clockwise;
        std::optional<bool> m_Wireframe;
        std::optional<bool> m_SeamlessCubemaps;
        std::optional<bool> m_AlphaToCoverage;
        std::optional<BlendMode> m_Blend;
        std::optional<PolygonOffsetState> m_PolygonOffset;

        std::size_t m_Changes = 0;
    };

}