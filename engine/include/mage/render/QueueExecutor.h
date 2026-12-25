#pragma once

#include <mage/render/DrawCommand.h>

#include <vector>

namespace mage {

    struct RendererStats;

    namespace gfx {
        class GlState;
    }

    enum class QueueKind {
        Shadow,
        Opaque,
        Transparent
    };

    class QueueExecutor {
    public:
        virtual ~QueueExecutor() = default;

        virtual void execute(
            const std::vector<DrawCommand>& queue,
            QueueKind kind,
            gfx::GlState& state,
            RendererStats& stats
        ) = 0;
    };

}