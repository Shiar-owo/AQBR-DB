#include <gtest/gtest.h>
#include "aqbrdb/io/data_page.hpp"
#include "aqbrdb/io/disk_access.hpp"
#include "aqbrdb/io/storage_engine.hpp"
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

using namespace aqbrdb::core;
using namespace aqbrdb::io;

namespace {

std::filesystem::path testPath(const std::string& name) {
    return std::filesystem::temp_directory_path() / name;
}

void cleanup(const std::filesystem::path& path) {
    if (std::filesystem::exists(path)) {
        std::filesystem::remove(path);
    }
}

std::string readString(const DataPage& page, SlotId slotId) {
    Offset len = 0;
    const char* data = page.read(slotId, len);
    return std::string(data, len);
}

} // anonymous namespace

TEST(FileWriterTest, CrearArchivoNuevo) {
    auto path = testPath("aqbrdb_file_new.db");
    cleanup(path);
    DiskAccess writer(path.string());
    EXPECT_EQ(writer.fileSize(), 0u);
    cleanup(path);
}

TEST(FileWriterTest, EscrituraPosicionadaYLectura) {
    auto path = testPath("aqbrdb_file_roundtrip.db");
    cleanup(path);
    DiskAccess writer(path.string());
    const char* data = "abc123";
    writer.writeAt(0, data, 6);
    writer.flush();
    char buffer[6] {};
    writer.readAt(0, buffer, 6);
    EXPECT_EQ(std::string(buffer, 6), "abc123");
    cleanup(path);
}

TEST(FileWriterTest, EscrituraEnOffset) {
    auto path = testPath("aqbrdb_file_offset.db");
    cleanup(path);
    DiskAccess writer(path.string());
    writer.writeAt(0, "AAAA", 4);
    writer.writeAt(8, "BBBB", 4);
    char left[4] {};
    char right[4] {};
    writer.readAt(0, left, 4);
    writer.readAt(8, right, 4);
    EXPECT_EQ(std::string(left, 4), "AAAA");
    EXPECT_EQ(std::string(right, 4), "BBBB");
    cleanup(path);
}

TEST(FileWriterTest, TamanioArchivoCorrecto) {
    auto path = testPath("aqbrdb_file_size.db");
    cleanup(path);
    DiskAccess writer(path.string());
    writer.writeAt(128, "X", 1);
    EXPECT_EQ(writer.fileSize(), 129u);
    cleanup(path);
}

TEST(PageTest, InsertYLeer) {
    DataPage page(0);
    SlotId slot = page.insert("Hello DB", 8);
    EXPECT_EQ(readString(page, slot), "Hello DB");
}

TEST(PageTest, VariosRegistrosConsecutivos) {
    DataPage page(0);
    std::vector<std::string> values { "alfa", "beta", "gamma", "delta" };
    std::vector<SlotId> slots;
    for (const auto& value : values) {
        slots.push_back(page.insert(value.c_str(), static_cast<Offset>(value.size())));
    }
    for (size_t i = 0; i < values.size(); ++i) {
        EXPECT_EQ(readString(page, slots[i]), values[i]);
    }
}

TEST(PageTest, EliminarMarcaTombstone) {
    DataPage page(0);
    SlotId slot = page.insert("borrar", 6);
    page.remove(slot);
    Offset len = 0;
    EXPECT_THROW(page.read(slot, len), std::runtime_error);
}

TEST(PageTest, SlotFueraDeRangoLanza) {
    DataPage page(0);
    Offset len = 0;
    EXPECT_THROW(page.read(7, len), std::runtime_error);
}

TEST(PageTest, CompactEliminaTombstones) {
    DataPage page(0);
    page.insert("uno", 3);
    SlotId removed = page.insert("dos", 3);
    page.insert("tres", 4);
    page.remove(removed);
    page.compact();
    EXPECT_EQ(page.slotCount(), 2u);
    EXPECT_EQ(readString(page, 0), "uno");
    EXPECT_EQ(readString(page, 1), "tres");
}

TEST(PageTest, SerializacionRoundTrip) {
    DataPage original(42);
    SlotId slot = original.insert("persistencia", 12);
    char buffer[kPageSize];
    original.toBytes(buffer);
    DataPage restored = DataPage::fromBytes(buffer);
    EXPECT_EQ(restored.pageId(), 42u);
    EXPECT_EQ(readString(restored, slot), "persistencia");
}

TEST(DiskManagerTest, AllocarYLeer) {
    auto path = testPath("aqbrdb_disk_alloc.db");
    cleanup(path);
    StorageEngine disk(path.string());
    PageId pageId = disk.allocatePage();
    DataPage page = disk.readPage(pageId);
    EXPECT_EQ(pageId, 0u);
    EXPECT_EQ(page.pageId(), pageId);
    EXPECT_EQ(disk.pageCount(), 1u);
    cleanup(path);
}

TEST(DiskManagerTest, EscribirLeerDatos) {
    auto path = testPath("aqbrdb_disk_write.db");
    cleanup(path);
    StorageEngine disk(path.string());
    PageId pageId = disk.allocatePage();
    DataPage page = disk.readPage(pageId);
    SlotId slot = page.insert("dato en disco", 13);
    disk.writePage(pageId, page);
    disk.flush();
    StorageEngine reopened(path.string());
    DataPage restored = reopened.readPage(pageId);
    EXPECT_EQ(readString(restored, slot), "dato en disco");
    cleanup(path);
}

TEST(DiskManagerTest, PersistenciaTrasReinicio) {
    auto path = testPath("aqbrdb_disk_restart.db");
    cleanup(path);
    PageId pageId = 0;
    SlotId slot = 0;
    {
        StorageEngine disk(path.string());
        pageId = disk.allocatePage();
        DataPage page(pageId);
        slot = page.insert("sobrevive", 9);
        disk.writePage(pageId, page);
        disk.flush();
    }
    StorageEngine reopened(path.string());
    DataPage restored = reopened.readPage(pageId);
    EXPECT_EQ(readString(restored, slot), "sobrevive");
    cleanup(path);
}
