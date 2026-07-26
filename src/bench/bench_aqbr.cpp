#include "aqbrdb/cache/page_pool.hpp"
#include "aqbrdb/cache/lru_evictor.hpp"
#include "aqbrdb/cache/fifo_evictor.hpp"
#include "aqbrdb/cache/clock_evictor.hpp"
#include "aqbrdb/cache/aqbr_evictor.hpp"
#include "aqbrdb/io/storage_engine.hpp"
#include <chrono>
#include <filesystem>
#include <iostream>
#include <memory>
#include <random>
#include <string>
#include <vector>

using namespace aqbrdb::core;
using namespace aqbrdb::io;
using namespace aqbrdb::cache;

namespace {

struct Workload {
    std::string name;
    std::vector<PageId> accesses;
};

Workload makeSeq(size_t n) {
    Workload w;
    w.name = "seq";
    w.accesses.resize(n);
    for (size_t i = 0; i < n; ++i) w.accesses[i] = static_cast<PageId>(i);
    return w;
}

Workload makeRep(size_t n) {
    Workload w;
    w.name = "rep";
    w.accesses.resize(n, 0);
    return w;
}

Workload makeMix(size_t n) {
    Workload w;
    w.name = "mix";
    w.accesses.reserve(n);
    std::mt19937 rng(42);
    size_t blockSize = 50;
    for (size_t i = 0; i < n;) {
        size_t end = std::min(i + blockSize, n);
        for (; i < end; ++i) w.accesses.push_back(static_cast<PageId>(i));
        if (i < n) {
            w.accesses.push_back(static_cast<PageId>(rng() % n));
            ++i;
        }
    }
    return w;
}

Workload makeRand(size_t n) {
    Workload w;
    w.name = "rand";
    w.accesses.resize(n);
    std::mt19937 rng(42);
    for (size_t i = 0; i < n; ++i) w.accesses[i] = static_cast<PageId>(rng() % n);
    return w;
}

Workload makeSeqLoop(size_t n) {
    Workload w;
    w.name = "seq_loop";
    w.accesses.reserve(n * 5 + 5);
    for (int scan = 0; scan < 5; ++scan) {
        for (size_t i = 0; i < n; ++i) w.accesses.push_back(static_cast<PageId>(i));
    }
    for (int i = 0; i < 5; ++i) w.accesses.push_back(42);
    return w;
}

Workload makeCluster(size_t n) {
    Workload w;
    w.name = "cluster";
    w.accesses.resize(n);
    std::mt19937 rng(42);
    for (size_t i = 0; i < n; ++i) {
        if (rng() % 100 < 80) {
            w.accesses[i] = static_cast<PageId>(rng() % 100);
        } else {
            w.accesses[i] = static_cast<PageId>(100 + (rng() % (n - 100)));
        }
    }
    return w;
}

Workload makeScanMix(size_t n) {
    Workload w;
    w.name = "scan_mix";
    std::mt19937 rng(42);
    size_t scanSize = 200;
    w.accesses.reserve(scanSize * 2 + 10);
    for (size_t i = 0; i < scanSize; ++i) w.accesses.push_back(static_cast<PageId>(i));
    for (int i = 0; i < 10; ++i) w.accesses.push_back(static_cast<PageId>(rng() % n));
    for (size_t i = 0; i < scanSize; ++i) w.accesses.push_back(static_cast<PageId>(i));
    return w;
}

struct BenchResult {
    size_t hits = 0;
    size_t misses = 0;
    size_t replacements = 0;
    long long timeUs = 0;
};

BenchResult runWorkload(PagePool& pool, const Workload& w) {
    BenchResult r;
    auto start = std::chrono::steady_clock::now();
    for (PageId pid : w.accesses) {
        bool inPool = pool.inPool(pid);
        bool wasFull = (pool.freeFrames() == 0);
        DataPage* page = pool.fetchPage(pid);
        (void)page;
        if (inPool) {
            r.hits++;
        } else {
            r.misses++;
            if (wasFull) r.replacements++;
        }
        pool.unpinPage(pid, false);
    }
    auto end = std::chrono::steady_clock::now();
    r.timeUs = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
    return r;
}

using PolicyFactory = std::unique_ptr<ReplacementPolicy>(*)(size_t);

std::unique_ptr<ReplacementPolicy> makeLRU(size_t cap) {
    return std::make_unique<LRUEvictor>(cap);
}
std::unique_ptr<ReplacementPolicy> makeFIFO(size_t cap) {
    return std::make_unique<FIFOEvictor>(cap);
}
std::unique_ptr<ReplacementPolicy> makeClock(size_t cap) {
    return std::make_unique<ClockEvictor>(cap);
}
std::unique_ptr<ReplacementPolicy> makeAQBR(size_t cap) {
    return std::make_unique<AQBREvictor>(cap);
}

struct AlgoEntry {
    std::string name;
    PolicyFactory factory;
};

static const AlgoEntry kAlgos[] = {
    {"fifo",  makeFIFO},
    {"lru",   makeLRU},
    {"clock", makeClock},
    {"aqbr",  makeAQBR},
};

} // anonymous namespace

int main() {
    constexpr size_t kNumPages = 1000;
    const std::vector<size_t> kBufferSizes = {50, 100, 200, 500};
    constexpr int kRepetitions = 10;

    std::filesystem::path dbPath = std::filesystem::temp_directory_path() / "aqbrdb_bench_aqbr.db";
    std::filesystem::remove(dbPath);

    {
        StorageEngine disk(dbPath.string());
        for (size_t i = 0; i < kNumPages; ++i) {
            PageId pid = disk.allocatePage();
            DataPage page = disk.readPage(pid);
            int32_t dummy = static_cast<int32_t>(i);
            page.insert(reinterpret_cast<const char*>(&dummy), sizeof(dummy));
            disk.writePage(pid, page);
        }
        disk.flush();
    }

    std::vector<Workload> workloads;
    workloads.push_back(makeSeq(kNumPages));
    workloads.push_back(makeRep(kNumPages));
    workloads.push_back(makeMix(kNumPages));
    workloads.push_back(makeRand(kNumPages));
    workloads.push_back(makeSeqLoop(kNumPages));
    workloads.push_back(makeCluster(kNumPages));
    workloads.push_back(makeScanMix(kNumPages));

    std::cout << "algo,workload,buffer_size,hit_rate,misses,reads,replacements,time_us\n";

    for (const auto& algo : kAlgos) {
        for (size_t bufSize : kBufferSizes) {
            for (const auto& wl : workloads) {
                for (int rep = 0; rep < kRepetitions; ++rep) {
                    StorageEngine disk(dbPath.string());
                    auto policy = algo.factory(bufSize);
                    PagePool pool(bufSize, &disk, std::move(policy));
                    BenchResult r = runWorkload(pool, wl);
                    size_t total = r.hits + r.misses;
                    double hitRate = (total == 0) ? 0.0 : static_cast<double>(r.hits) / total;
                    std::cout << algo.name << ","
                              << wl.name << ","
                              << bufSize << ","
                              << hitRate << ","
                              << r.misses << ","
                              << r.misses << ","
                              << r.replacements << ","
                              << r.timeUs << "\n";
                }
            }
        }
    }

    std::filesystem::remove(dbPath);
    return 0;
}
