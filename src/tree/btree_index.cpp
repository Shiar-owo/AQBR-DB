#include "aqbrdb/tree/btree_index.hpp"
#include <algorithm>
#include <cstring>

namespace aqbrdb::tree {

BTreeIndex::BTreeIndex(cache::PagePool* pool)
    : m_pool(pool)
{
    if (m_pool->diskPageCount() > 0) {
        loadHeader();
    }
}

void BTreeIndex::initNewTree() {
    core::PageId headerPid = kHeaderPageId;
    m_pool->newPage(headerPid);
    m_pool->unpinPage(headerPid, true);
    writeHeader();
    core::PageId leafPid = createLeaf();
    m_rootPageId = leafPid;
    m_height = 1;
    writeHeader();
}

void BTreeIndex::loadHeader() {
    io::DataPage* page = m_pool->fetchPage(kHeaderPageId);
    BTreeHeader hdr;
    std::memcpy(&hdr, page->rawData(), sizeof(hdr));
    m_rootPageId = hdr.rootPageId;
    m_height = hdr.height;
    m_pool->unpinPage(kHeaderPageId, false);
}

void BTreeIndex::writeHeader() {
    io::DataPage* page = m_pool->fetchPage(kHeaderPageId);
    BTreeHeader hdr;
    hdr.magic = kHeaderMagic;
    hdr.version = kMetaVersion;
    hdr.height = static_cast<uint16_t>(m_height);
    hdr.rootPageId = m_rootPageId;
    std::memcpy(page->rawData(), &hdr, sizeof(hdr));
    m_pool->unpinPage(kHeaderPageId, true);
}

bool BTreeIndex::isLeafPage(core::PageId pid) const {
    if (pid == core::kInvalidPageId) return true;
    io::DataPage* page = m_pool->fetchPage(pid);
    bool leaf;
    std::memcpy(&leaf, page->rawData() + 4, sizeof(leaf));
    m_pool->unpinPage(pid, false);
    return leaf;
}

BTreeIndex::BTreeLeaf BTreeIndex::readLeaf(core::PageId pid) const {
    io::DataPage* page = m_pool->fetchPage(pid);
    BTreeLeaf node;
    std::memcpy(&node, page->rawData(), sizeof(node));
    m_pool->unpinPage(pid, false);
    return node;
}

void BTreeIndex::writeLeaf(core::PageId pid, const BTreeLeaf& node) {
    io::DataPage* page = m_pool->fetchPage(pid);
    std::memcpy(page->rawData(), &node, sizeof(node));
    m_pool->unpinPage(pid, true);
}

BTreeIndex::BTreeInternal BTreeIndex::readInternal(core::PageId pid) const {
    io::DataPage* page = m_pool->fetchPage(pid);
    BTreeInternal node;
    std::memcpy(&node, page->rawData(), sizeof(node));
    m_pool->unpinPage(pid, false);
    return node;
}

void BTreeIndex::writeInternal(core::PageId pid, const BTreeInternal& node) {
    io::DataPage* page = m_pool->fetchPage(pid);
    std::memcpy(page->rawData(), &node, sizeof(node));
    m_pool->unpinPage(pid, true);
}

core::PageId BTreeIndex::createLeaf() {
    core::PageId pid = core::kInvalidPageId;
    m_pool->newPage(pid);
    BTreeLeaf node;
    std::memset(&node, 0, sizeof(node));
    node.magic = kNodeMagic;
    node.isLeaf = true;
    io::DataPage* page = m_pool->fetchPage(pid);
    std::memcpy(page->rawData(), &node, sizeof(node));
    m_pool->unpinPage(pid, true);
    return pid;
}

core::PageId BTreeIndex::createInternal() {
    core::PageId pid = core::kInvalidPageId;
    m_pool->newPage(pid);
    BTreeInternal node;
    std::memset(&node, 0, sizeof(node));
    node.magic = kNodeMagic;
    node.isLeaf = false;
    io::DataPage* page = m_pool->fetchPage(pid);
    std::memcpy(page->rawData(), &node, sizeof(node));
    m_pool->unpinPage(pid, true);
    return pid;
}

core::PageId BTreeIndex::findLeafPage(int32_t key) const {
    core::PageId current = m_rootPageId;
    while (!isLeafPage(current)) {
        BTreeInternal node = readInternal(current);
        size_t i = 0;
        while (i < node.size && key >= node.keys[i]) i++;
        current = node.children[i];
    }
    return current;
}

void BTreeIndex::insert(int32_t key, core::RecordAddr rid) {
    if (m_rootPageId == core::kInvalidPageId) {
        initNewTree();
    }
    auto split = insertRecursive(m_rootPageId, key, rid);
    if (split.has_value()) {
        core::PageId newRoot = createInternal();
        BTreeInternal rootNode;
        std::memset(&rootNode, 0, sizeof(rootNode));
        rootNode.magic = kNodeMagic;
        rootNode.isLeaf = false;
        rootNode.size = 1;
        rootNode.keys[0] = split->separator;
        rootNode.children[0] = m_rootPageId;
        rootNode.children[1] = split->rightPage;
        writeInternal(newRoot, rootNode);
        m_rootPageId = newRoot;
        m_height++;
        writeHeader();
    }
}

std::optional<core::RecordAddr> BTreeIndex::search(int32_t key) const {
    if (m_rootPageId == core::kInvalidPageId) return std::nullopt;
    core::PageId leafPid = findLeafPage(key);
    BTreeLeaf leaf = readLeaf(leafPid);
    for (uint16_t i = 0; i < leaf.size; ++i) {
        if (leaf.entries[i].key == key) {
            return leaf.entries[i].rid;
        }
    }
    return std::nullopt;
}

std::vector<core::RecordAddr> BTreeIndex::rangeScan(int32_t startKey, int32_t endKey) const {
    std::vector<core::RecordAddr> results;
    if (m_rootPageId == core::kInvalidPageId || startKey > endKey) return results;
    core::PageId current = findLeafPage(startKey);
    while (current != core::kInvalidPageId) {
        BTreeLeaf leaf = readLeaf(current);
        for (uint16_t i = 0; i < leaf.size; ++i) {
            if (leaf.entries[i].key >= startKey && leaf.entries[i].key <= endKey) {
                results.push_back(leaf.entries[i].rid);
            }
        }
        if (leaf.size > 0 && leaf.entries[leaf.size - 1].key >= endKey) break;
        current = leaf.next;
    }
    return results;
}

std::optional<BTreeIndex::NodeSplit> BTreeIndex::insertRecursive(core::PageId pid, int32_t key, core::RecordAddr rid) {
    if (isLeafPage(pid)) {
        return insertIntoLeaf(pid, key, rid);
    }
    BTreeInternal node = readInternal(pid);
    size_t i = 0;
    while (i < node.size && key >= node.keys[i]) i++;
    auto split = insertRecursive(node.children[i], key, rid);
    if (split.has_value()) {
        return insertIntoInternal(pid, *split);
    }
    return std::nullopt;
}

std::optional<BTreeIndex::NodeSplit> BTreeIndex::insertIntoLeaf(core::PageId pid, int32_t key, core::RecordAddr rid) {
    BTreeLeaf node = readLeaf(pid);
    for (uint16_t i = 0; i < node.size; ++i) {
        if (node.entries[i].key == key) {
            node.entries[i].rid = rid;
            writeLeaf(pid, node);
            return std::nullopt;
        }
    }
    if (node.size < kMaxLeafSlots) {
        node.entries[node.size] = {key, rid};
        node.size++;
        std::sort(node.entries, node.entries + node.size,
                  [](const IndexEntry& a, const IndexEntry& b) { return a.key < b.key; });
        writeLeaf(pid, node);
        return std::nullopt;
    }
    IndexEntry all[kMaxLeafSlots + 1];
    std::memcpy(all, node.entries, node.size * sizeof(IndexEntry));
    all[node.size] = {key, rid};
    uint16_t total = node.size + 1;
    std::sort(all, all + total,
              [](const IndexEntry& a, const IndexEntry& b) { return a.key < b.key; });
    uint16_t mid = total / 2;
    BTreeLeaf left, right;
    std::memset(&left, 0, sizeof(left));
    std::memset(&right, 0, sizeof(right));
    left.magic = kNodeMagic; left.isLeaf = true;
    right.magic = kNodeMagic; right.isLeaf = true;
    for (uint16_t i = 0; i < mid; ++i) left.entries[i] = all[i];
    left.size = mid;
    for (uint16_t i = mid; i < total; ++i) right.entries[i - mid] = all[i];
    right.size = total - mid;
    right.next = node.next;
    left.next = createLeaf();
    writeLeaf(pid, left);
    writeLeaf(left.next, right);
    NodeSplit result;
    result.separator = right.entries[0].key;
    result.rightPage = left.next;
    return result;
}

std::optional<BTreeIndex::NodeSplit> BTreeIndex::insertIntoInternal(core::PageId pid, const NodeSplit& split) {
    BTreeInternal node = readInternal(pid);
    if (node.size < kMaxInternalKeys) {
        int32_t sep = split.separator;
        size_t pos = 0;
        while (pos < node.size && node.keys[pos] < sep) pos++;
        for (size_t i = node.size; i > pos; --i) {
            node.keys[i] = node.keys[i - 1];
            node.children[i + 1] = node.children[i];
        }
        node.keys[pos] = sep;
        node.children[pos + 1] = split.rightPage;
        node.size++;
        writeInternal(pid, node);
        return std::nullopt;
    }
    int32_t sep = split.separator;
    int32_t allKeys[kMaxInternalKeys + 1];
    core::PageId allChildren[kMaxInternalKeys + 2];
    std::memcpy(allKeys, node.keys, sizeof(node.keys[0]) * node.size);
    std::memcpy(allChildren, node.children, sizeof(node.children[0]) * (node.size + 1));
    size_t pos = 0;
    while (pos < node.size && allKeys[pos] < sep) pos++;
    for (size_t i = node.size; i > pos; --i) {
        allKeys[i] = allKeys[i - 1];
        allChildren[i + 1] = allChildren[i];
    }
    allKeys[pos] = sep;
    allChildren[pos + 1] = split.rightPage;
    size_t total = node.size + 1;
    size_t mid = total / 2;
    BTreeInternal left, right;
    std::memset(&left, 0, sizeof(left));
    std::memset(&right, 0, sizeof(right));
    left.magic = kNodeMagic; left.isLeaf = false;
    right.magic = kNodeMagic; right.isLeaf = false;
    for (size_t i = 0; i < mid; ++i) left.keys[i] = allKeys[i];
    for (size_t i = 0; i <= mid; ++i) left.children[i] = allChildren[i];
    left.size = static_cast<uint16_t>(mid);
    int32_t promoted = allKeys[mid];
    for (size_t i = mid + 1; i < total; ++i) right.keys[i - mid - 1] = allKeys[i];
    for (size_t i = mid + 1; i <= total; ++i) right.children[i - mid - 1] = allChildren[i];
    right.size = static_cast<uint16_t>(total - mid - 1);
    writeInternal(pid, left);
    core::PageId rightPid = createInternal();
    writeInternal(rightPid, right);
    NodeSplit result;
    result.separator = promoted;
    result.rightPage = rightPid;
    return result;
}

} // namespace aqbrdb::tree
