#pragma once

#include <chrono>

namespace mage {

    class Time {
    public:
        Time();

        void tick();

        void resetFrameTime();

        float getDeltaTime() const;
        float getRawDeltaTime() const;

    private:
        // Rather than repeatedly writing the fully qualified clock type, we create a private type alias.
        // This also means that if we ever need to change the underlying clock implementation, it is defined in one place.
        using Clock = std::chrono::steady_clock;

        Clock::time_point m_LastFrameTime;

        float m_DeltaTime = 0.0f;
        float m_RawDeltaTime = 0.0f;

        static constexpr float maxDeltaTime = 0.1f;
    };

}