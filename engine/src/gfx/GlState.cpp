#include <mage/gfx/GlState.h>
#include <glad/glad.h>
#include <cassert>

namespace mage::gfx {
    namespace {
        template <typename T, typename Action>
        void updateCached(std::optional<T>& cached, T requested, std::size_t& changes, Action action) {
            if (cached.has_value() && *cached == requested) {
                return;
            }

            action(requested);

            cached = requested;
            ++changes;
        }
    }

    void GlState::invalidate() noexcept {
        m_DepthTest.reset();
        m_DepthWrite.reset();
        m_DepthFunction.reset();

        m_CullEnabled.reset();
        m_CullFace.reset();

        m_Clockwise.reset();
        m_Wireframe.reset();
        m_SeamlessCubemaps.reset();

        m_BlendDisabledKnown = false;
    }

    void GlState::setDepthWrite(bool enabled) {
        updateCached(m_DepthWrite, enabled, m_Changes,
            [](bool value) {
                glDepthMask(value ? GL_TRUE : GL_FALSE);
            }
        );
    }

    void GlState::setDepthFunction(DepthFunction function) {
        updateCached(m_DepthFunction, function, m_Changes,
            [](DepthFunction value) {
                glDepthFunc(value == DepthFunction::LessEqual ? GL_LEQUAL : GL_LESS);
            }
        );
    }

    void GlState::setCullMode(CullMode mode) {
        const bool enabled = mode != CullMode::None;

        updateCached(m_CullEnabled, enabled, m_Changes,
            [](bool value) {
                if (value) {
                    glEnable(GL_CULL_FACE);
                }
                else {
                    glDisable(GL_CULL_FACE);
                }
            }
        );

        if (!enabled) {
            return;
        }

        updateCached(m_CullFace, mode, m_Changes,
            [](CullMode value) {
                glCullFace(value == CullMode::Back ? GL_BACK : GL_FRONT);
            }
        );
    }

    void GlState::setFrontFaceClockwise(bool clockwise) {
        updateCached(
            m_Clockwise,
            clockwise,
            m_Changes,

            [](bool value) {
                glFrontFace(value ? GL_CW : GL_CCW);
            }
        );
    }

    void GlState::setWireframe(bool enabled) {
        updateCached(
            m_Wireframe,
            enabled,
            m_Changes,

            [](bool value) {
                glPolygonMode(
                    GL_FRONT_AND_BACK,
                    value ? GL_LINE : GL_FILL
                );
            }
        );
    }

    void GlState::setSeamlessCubemaps(bool enabled) {
        updateCached(
            m_SeamlessCubemaps,
            enabled,
            m_Changes,

            [](bool value) {
                if (value) {
                    glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
                }
                else {
                    glDisable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
                }
            }
        );
    }

    void GlState::apply(const RenderState& state) {
        assert(state.blend == BlendMode::Opaque);

        updateCached(m_DepthTest, state.depthTest, m_Changes,
            [](bool enabled) {
                if (enabled) {
                    glEnable(GL_DEPTH_TEST);
                }
                else {
                    glDisable(GL_DEPTH_TEST);
                }
            }
        );

        setDepthFunction(state.depthFunction);

        setDepthWrite(state.depthWrite);
        setCullMode(state.cull);

        if (!m_BlendDisabledKnown) {
            glDisable(GL_BLEND);

            m_BlendDisabledKnown = true;
            ++m_Changes;
        }
    }
}