#ifndef AQBRDB_CACHE_AQBR_EVICTOR_HPP
#define AQBRDB_CACHE_AQBR_EVICTOR_HPP

#include "aqbrdb/core/types.hpp"
#include "aqbrdb/cache/replacement_policy.hpp"
#include <deque>
#include <string>
#include <unordered_map>

namespace aqbrdb::cache {

class AQBREvictor : public ReplacementPolicy {
public:
    explicit AQBREvictor(size_t capacity,
                         double alpha = 0.5,
                         double beta = 0.3,
                         double gamma = 0.2);

    void pageAccess(core::FrameId frameId) override;
    core::FrameId chooseVictim() override;
    void frameAdded(core::FrameId frameId) override;
    void frameRemoved(core::FrameId frameId) override;
    std::string name() const override;

    void setWeights(double alpha, double beta, double gamma);
    void clearStats();

private:
    struct PageStats {
        int accessCount = 0;
        int lastAccessTime = 0;
        double cachedPriority = 0.0;
        bool dirtyPriority = true;
    };

    double recencyScore(int lastAccess, int currentTime) const;
    double frequencyScore(int count, int maxCount) const;
    double sequentialScore() const;
    double calculatePriority(core::FrameId frameId);
    void updateSequentialWindow(core::FrameId frameId);

    size_t m_capacity;
    double m_alpha;
    double m_beta;
    double m_gamma;
    int m_clock = 0;

    std::unordered_map<core::FrameId, PageStats> m_stats;
    std::unordered_map<core::FrameId, bool> m_pins;
    std::deque<core::FrameId> m_sequentialWindow;

    static constexpr size_t kWindowSize = 20;
};

} // namespace aqbrdb::cache
#endif
