#include <mage/core/Time.h>

#include <algorithm>

namespace mage {
	Time::Time() : m_LastFrameTime(Clock::now()) {

	}

    void Time::tick() {
        const auto currentTime = Clock::now();

        const auto elapsed = currentTime - m_LastFrameTime;

        m_LastFrameTime = currentTime;
        m_RawDeltaTime = std::chrono::duration<float>(elapsed).count();
        m_DeltaTime = std::clamp(m_RawDeltaTime, 0.0f, maxDeltaTime);
    }

    void Time::resetFrameTime() {
        m_LastFrameTime = Clock::now();

        m_DeltaTime = 0.0f;
        m_RawDeltaTime = 0.0f;
    }

    float Time::getDeltaTime() const {
        return m_DeltaTime;
    }

    float Time::getRawDeltaTime() const {
        return m_RawDeltaTime;
    }
}