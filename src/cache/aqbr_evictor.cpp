#include "aqbrdb/cache/aqbr_evictor.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace aqbrdb::cache {

AQBREvictor::AQBREvictor(size_t capacity, double alpha, double beta, double gamma)
    : m_capacity(capacity)
    , m_alpha(alpha)
    , m_beta(beta)
    , m_gamma(gamma)
{
}

void AQBREvictor::pageAccess(core::FrameId frameId) {
    auto& stat = m_stats[frameId];
    stat.accessCount++;
    stat.lastAccessTime = m_clock++;
    m_pins[frameId] = true;
    updateSequentialWindow(frameId);
}

core::FrameId AQBREvictor::chooseVictim() {
    core::FrameId victim = core::kInvalidFrameId;
    double minPriority = std::numeric_limits<double>::max();

    for (const auto& entry : m_pins) {
        core::FrameId fid = entry.first;
        bool pinned = entry.second;
        if (pinned) continue;
        double prio = calculatePriority(fid);
        if (prio < minPriority) {
            minPriority = prio;
            victim = fid;
        }
    }

    if (victim != core::kInvalidFrameId) {
        m_pins.erase(victim);
        m_stats.erase(victim);
    }
    return victim;
}

void AQBREvictor::frameAdded(core::FrameId frameId) {
    m_pins[frameId] = false;
    if (m_stats.find(frameId) == m_stats.end()) {
        m_stats[frameId] = PageStats{};
    }
}

void AQBREvictor::frameRemoved(core::FrameId frameId) {
    m_pins.erase(frameId);
    m_stats.erase(frameId);
}

std::string AQBREvictor::name() const {
    return "AQBR";
}

void AQBREvictor::setWeights(double alpha, double beta, double gamma) {
    m_alpha = alpha;
    m_beta = beta;
    m_gamma = gamma;
}

void AQBREvictor::clearStats() {
    m_stats.clear();
    m_pins.clear();
    m_clock = 0;
    m_sequentialWindow.clear();
}

double AQBREvictor::recencyScore(int lastAccess, int currentTime) const {
    return 1.0 / (currentTime - lastAccess + 1);
}

double AQBREvictor::frequencyScore(int count, int maxCount) const {
    if (maxCount == 0) return 0.0;
    return static_cast<double>(count) / maxCount;
}

double AQBREvictor::sequentialScore() const {
    if (m_sequentialWindow.size() < 2) return 0.0;

    int sequentialTransitions = 0;
    int totalTransitions = static_cast<int>(m_sequentialWindow.size()) - 1;

    for (size_t i = 1; i < m_sequentialWindow.size(); ++i) {
        if (m_sequentialWindow[i] == m_sequentialWindow[i - 1] + 1) {
            sequentialTransitions++;
        }
    }

    return static_cast<double>(sequentialTransitions) / totalTransitions;
}

double AQBREvictor::calculatePriority(core::FrameId frameId) {
    auto it = m_stats.find(frameId);
    if (it == m_stats.end()) return 0.0;

    auto& stat = it->second;

    int maxCount = 1;
    for (const auto& entry : m_stats) {
        maxCount = std::max(maxCount, entry.second.accessCount);
    }

    double rec = recencyScore(stat.lastAccessTime, m_clock);
    double freq = frequencyScore(stat.accessCount, maxCount);
    double seq = sequentialScore();

    return m_alpha * rec + m_beta * freq + m_gamma * seq;
}

void AQBREvictor::updateSequentialWindow(core::FrameId frameId) {
    m_sequentialWindow.push_back(frameId);
    if (m_sequentialWindow.size() > kWindowSize) {
        m_sequentialWindow.pop_front();
    }
}

} // namespace aqbrdb::cache
