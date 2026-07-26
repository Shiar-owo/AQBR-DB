#ifndef AQBRDB_TREE_BTREE_INDEX_HPP
#define AQBRDB_TREE_BTREE_INDEX_HPP

#include "aqbrdb/cache/page_pool.hpp"
#include "aqbrdb/core/types.hpp"
#include <optional>
#include <vector>

namespace aqbrdb::tree {

struct IndexEntry {
    int32_t key = 0;
    core::RecordAddr rid;
};

class BTreeIndex {
public:
    static constexpr core::PageId kHeaderPageId = 0;
    static constexpr uint32_t kHeaderMagic = 0x44425848;
    static constexpr uint32_t kNodeMagic = 0x44425849;
    static constexpr uint16_t kMetaVersion = 1;
    static constexpr uint16_t kMaxLeafSlots = 31;
    static constexpr uint16_t kMaxInternalKeys = 63;

    struct BTreeHeader {
        uint32_t magic = kHeaderMagic;
        uint16_t version = kMetaVersion;
        uint16_t height = 1;
        core::PageId rootPageId = core::kInvalidPageId;
    };

    struct BTreeLeaf {
        uint32_t magic = kNodeMagic;
        bool isLeaf = true;
        uint16_t size = 0;
        core::PageId next = core::kInvalidPageId;
        IndexEntry entries[kMaxLeafSlots] = {};
    };

    struct BTreeInternal {
        uint32_t magic = kNodeMagic;
        bool isLeaf = false;
        uint16_t size = 0;
        core::PageId children[kMaxInternalKeys + 1] = {};
        int32_t keys[kMaxInternalKeys] = {};
    };

    struct NodeSplit {
        int32_t separator = 0;
        core::PageId rightPage = core::kInvalidPageId;
    };

    explicit BTreeIndex(cache::PagePool* pool);

    void insert(int32_t key, core::RecordAddr rid);
    std::optional<core::RecordAddr> search(int32_t key) const;
    std::vector<core::RecordAddr> rangeScan(int32_t startKey, int32_t endKey) const;

    core::PageId rootPageId() const { return m_rootPageId; }
    size_t height() const { return m_height; }

private:
    void initNewTree();
    void loadHeader();
    void writeHeader();
    bool isLeafPage(core::PageId pid) const;
    BTreeLeaf readLeaf(core::PageId pid) const;
    void writeLeaf(core::PageId pid, const BTreeLeaf& node);
    BTreeInternal readInternal(core::PageId pid) const;
    void writeInternal(core::PageId pid, const BTreeInternal& node);
    core::PageId createLeaf();
    core::PageId createInternal();
    core::PageId findLeafPage(int32_t key) const;
    std::optional<NodeSplit> insertRecursive(core::PageId pid, int32_t key, core::RecordAddr rid);
    std::optional<NodeSplit> insertIntoLeaf(core::PageId pid, int32_t key, core::RecordAddr rid);
    std::optional<NodeSplit> insertIntoInternal(core::PageId pid, const NodeSplit& split);

    cache::PagePool* m_pool;
    core::PageId m_rootPageId = core::kInvalidPageId;
    size_t m_height = 1;
};

} // namespace aqbrdb::tree
#endif
