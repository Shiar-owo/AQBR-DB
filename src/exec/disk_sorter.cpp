#include "aqbrdb/exec/disk_sorter.hpp"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <memory>
#include <queue>
#include <stdexcept>
#include <optional>
#include <unistd.h>

namespace aqbrdb::exec {

namespace {

void writeRow(std::ofstream& out, const DataRow& row) {
    uint32_t cols = static_cast<uint32_t>(row.values.size());
    out.write(reinterpret_cast<const char*>(&cols), sizeof(cols));
    for (int32_t val : row.values) {
        out.write(reinterpret_cast<const char*>(&val), sizeof(val));
    }
}

bool readRow(std::ifstream& in, DataRow& row) {
    uint32_t cols = 0;
    if (!in.read(reinterpret_cast<char*>(&cols), sizeof(cols))) {
        return false;
    }
    row.values.assign(cols, 0);
    for (uint32_t i = 0; i < cols; ++i) {
        if (!in.read(reinterpret_cast<char*>(&row.values[i]), sizeof(int32_t))) {
            throw std::runtime_error("DiskSorter: corrupt temp run");
        }
    }
    return true;
}

class RunReader {
public:
    RunReader(const std::filesystem::path& path, size_t index)
        : m_path(path), m_index(index), m_in(path, std::ios::binary)
    {
        if (!m_in) {
            throw std::runtime_error("DiskSorter: cannot open temp run");
        }
        advance();
    }

    ~RunReader() {
        m_in.close();
        std::error_code ignored;
        std::filesystem::remove(m_path, ignored);
    }

    bool hasValue() const { return m_current.has_value(); }
    const DataRow& current() const { return *m_current; }
    size_t index() const { return m_index; }

    DataRow pop() {
        DataRow val = *m_current;
        advance();
        return val;
    }

private:
    std::filesystem::path m_path;
    size_t m_index;
    std::ifstream m_in;
    std::optional<DataRow> m_current;

    void advance() {
        DataRow row;
        if (readRow(m_in, row)) {
            m_current = std::move(row);
        } else {
            m_current.reset();
        }
    }
};

std::filesystem::path makeRunPath(const std::filesystem::path& tempDir, size_t idx) {
    return tempDir / ("aqbrdb_sort_run_" + std::to_string(::getpid()) + "_" + std::to_string(idx) + ".bin");
}

struct HeapEntry {
    DataRow row;
    size_t readerIdx = 0;
};

} // anonymous namespace

RowCollection DiskSorter::sort(const RowCollection& input, size_t keyColumn, size_t memoryLimitRows) {
    return sort(input, keyColumn, memoryLimitRows, std::filesystem::temp_directory_path());
}

RowCollection DiskSorter::sort(const RowCollection& input, size_t keyColumn,
                                size_t memoryLimitRows, const std::filesystem::path& tempDir)
{
    if (memoryLimitRows == 0) memoryLimitRows = 1;
    std::filesystem::create_directories(tempDir);

    std::vector<std::filesystem::path> runs;
    for (size_t i = 0; i < input.size(); i += memoryLimitRows) {
        size_t end = std::min(input.size(), i + memoryLimitRows);
        RowCollection chunk(input.begin() + static_cast<std::ptrdiff_t>(i),
                            input.begin() + static_cast<std::ptrdiff_t>(end));
        std::sort(chunk.begin(), chunk.end(), [keyColumn](const DataRow& a, const DataRow& b) {
            return a.get(keyColumn) < b.get(keyColumn);
        });

        std::filesystem::path path = makeRunPath(tempDir, runs.size());
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        if (!out) {
            throw std::runtime_error("DiskSorter: cannot create temp run");
        }
        for (const DataRow& row : chunk) {
            writeRow(out, row);
        }
        out.close();
        runs.push_back(path);
    }

    std::vector<std::unique_ptr<RunReader>> readers;
    readers.reserve(runs.size());
    for (size_t i = 0; i < runs.size(); ++i) {
        readers.push_back(std::make_unique<RunReader>(runs[i], i));
    }

    RowCollection result;
    result.reserve(input.size());

    auto compare = [keyColumn](const HeapEntry& a, const HeapEntry& b) {
        int32_t aKey = a.row.get(keyColumn);
        int32_t bKey = b.row.get(keyColumn);
        if (aKey != bKey) return aKey > bKey;
        return a.readerIdx > b.readerIdx;
    };
    std::priority_queue<HeapEntry, std::vector<HeapEntry>, decltype(compare)> heap(compare);

    for (auto& reader : readers) {
        if (reader->hasValue()) {
            heap.push({reader->pop(), reader->index()});
        }
    }

    while (!heap.empty()) {
        HeapEntry entry = heap.top();
        heap.pop();
        result.push_back(std::move(entry.row));
        if (readers[entry.readerIdx]->hasValue()) {
            heap.push({readers[entry.readerIdx]->pop(), entry.readerIdx});
        }
    }

    if (result.size() != input.size()) {
        throw std::runtime_error("DiskSorter: incomplete merge");
    }

    return result;
}

} // namespace aqbrdb::exec
