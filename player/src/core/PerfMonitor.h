#pragma once

#include "platform/PlatformUtils.h"

#include <cstdint>
#include <deque>

namespace ba {

struct PerfStats {
    float fps = 0.0f;
    float frameTimeMs = 0.0f;
    double workingSetMB = 0.0;
    double privateBytesMB = 0.0;
    double peakWorkingSetMB = 0.0;
};

class PerfMonitor {
public:
    void update(float dtSeconds) {
        if (dtSeconds <= 0.0f) return;

        m_frameTimes.push_back(dtSeconds);
        m_accum += dtSeconds;
        while (m_frameTimes.size() > 120) {
            m_accum -= m_frameTimes.front();
            m_frameTimes.pop_front();
        }

        if (!m_frameTimes.empty() && m_accum > 0.0f) {
            m_stats.frameTimeMs = (m_accum / static_cast<float>(m_frameTimes.size())) * 1000.0f;
            m_stats.fps = static_cast<float>(m_frameTimes.size()) / m_accum;
        }

        m_memPollTimer += dtSeconds;
        if (m_memPollTimer >= 0.5f) {
            m_memPollTimer = 0.0f;
            sampleProcessMemory();
        }
    }

    const PerfStats& stats() const { return m_stats; }

private:
    void sampleProcessMemory() {
        platform::ProcessMemorySample sample{};
        if (platform::sampleProcessMemory(sample)) {
            m_stats.workingSetMB = sample.workingSetMB;
            m_stats.privateBytesMB = sample.privateBytesMB;
            m_stats.peakWorkingSetMB = sample.peakWorkingSetMB;
        }
    }

    std::deque<float> m_frameTimes;
    float m_accum = 0.0f;
    float m_memPollTimer = 1.0f;
    PerfStats m_stats;
};

} // namespace ba
