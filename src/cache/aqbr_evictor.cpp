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
    updateRecentWindow(frameId);
}

core::FrameId AQBREvictor::chooseVictim() {
    core::FrameId victim = core::kInvalidFrameId;
    double minPriority = std::numeric_limits<double>::max();
    size_t checked = 0;

    for (const auto& entry : m_pins) {
        core::FrameId fid = entry.first;
        if (entry.second) continue;

        double prio = calculatePriority(fid);
        if (prio < minPriority) {
            minPriority = prio;
            victim = fid;
            if (prio < kPriorityThreshold) break;
        }

        checked++;
        if (checked >= kMaxSample) break;
    }

    if (victim == core::kInvalidFrameId) return victim;

    m_pins.erase(victim);
    m_stats.erase(victim);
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
    m_recentQueue.clear();
    m_recentSet.clear();
}

double AQBREvictor::recencyScore(int lastAccess, int currentTime) const {
    return 1.0 / (currentTime - lastAccess + 1);
}

double AQBREvictor::frequencyScore(int count) const {
    return static_cast<double>(count) / (1.0 + count);
}

double AQBREvictor::sequentialScore(core::FrameId frameId) const {
    if (m_recentSet.empty()) return 0.0;
    int neighbors = 0;
    if (m_recentSet.find(frameId - 1) != m_recentSet.end()) ++neighbors;
    if (m_recentSet.find(frameId + 1) != m_recentSet.end()) ++neighbors;
    return neighbors / 2.0;
}

double AQBREvictor::calculatePriority(core::FrameId frameId) {
    auto it = m_stats.find(frameId);
    if (it == m_stats.end()) return 0.0;

    auto& stat = it->second;
    double rec = recencyScore(stat.lastAccessTime, m_clock);
    double freq = frequencyScore(stat.accessCount);
    double seq = sequentialScore(frameId);

    return m_alpha * rec + m_beta * freq + m_gamma * seq;
}

void AQBREvictor::updateRecentWindow(core::FrameId frameId) {
    m_recentSet.insert(frameId);
    m_recentQueue.push_back(frameId);
    if (m_recentQueue.size() > kWindowSize) {
        core::FrameId old = m_recentQueue.front();
        m_recentQueue.pop_front();
        m_recentSet.erase(old);
    }
}

} // namespace aqbrdb::cache
