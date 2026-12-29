#include "../TestFramework.h"
#include "../../asset/AssetArchive.cpp"

/**
 * Asset archive (.asset) format test
 *
 * The archive is built by hand (like ArchiveBuilder does it) from in-memory payloads,
 * written to a file, loaded and then verified. In-memory payloads keep the test
 * independent of the working directory.
 */
static void test_asset_archive() {
    const char payload_a[] = "Asset one";         // 9 characters
    const char payload_b[] = "Asset two content"; // 17 characters

    const uint32 payload_a_size = (uint32) (sizeof(payload_a) - 1);
    const uint32 payload_b_size = (uint32) (sizeof(payload_b) - 1);

    const uint32 asset_count = 2;
    const uint32 dependency_count = 0;

    // Fixed size header: 3 * 4 bytes + asset elements (+ dependencies)
    const uint32 header_size = (uint32) (
        sizeof(int32) * 3
        + asset_count * sizeof(AssetArchiveElement)
        + dependency_count * sizeof(uint32)
    );

    alignas(8) byte archive_buffer[4096];
    memset(archive_buffer, 0, sizeof(archive_buffer));

    byte* header = archive_buffer;

    header = write_le(header, (int32) ASSET_ARCHIVE_VERSION);
    header = write_le(header, asset_count);
    header = write_le(header, dependency_count);

    // Asset a
    header = write_le(header, (uint32) ASSET_TYPE_GENERAL);
    header = write_le(header, (uint32) header_size);
    header = write_le(header, payload_a_size);
    header = write_le(header, payload_a_size);
    header = write_le(header, (uint32) 0); // dependency start
    header = write_le(header, (uint32) 0); // dependency count

    // Asset b
    header = write_le(header, (uint32) ASSET_TYPE_GENERAL);
    header = write_le(header, (uint32) (header_size + payload_a_size));
    header = write_le(header, payload_b_size);
    header = write_le(header, payload_b_size);
    header = write_le(header, (uint32) 0);
    header = write_le(header, (uint32) 0);

    // Payloads
    memcpy(archive_buffer + header_size, payload_a, payload_a_size);
    memcpy(archive_buffer + header_size + payload_a_size, payload_b, payload_b_size);

    const size_t archive_size = header_size + payload_a_size + payload_b_size;

    /////////////////////////////////////////////////
    // Write the archive file
    /////////////////////////////////////////////////
    // Own file name (never touches a real archive) and it is written next to the executable
    // so the test doesn't litter the repository
    char archive_path[PATH_MAX_LENGTH];
    relative_to_absolute("./test_asset_archive.asset", archive_path);

    FileBody archive_file = {
        archive_size,
        archive_buffer
    };

    TEST_TRUE(file_write(archive_path, &archive_file));

    /////////////////////////////////////////////////
    // Load the archive file
    /////////////////////////////////////////////////
    BufferMemory mem = {};
    buffer_alloc(&mem, 64 * KILOBYTE, 64 * KILOBYTE);

    AssetArchive archive = {};
    archive.data = (byte *) memory_get(&mem, 16 * KILOBYTE, alignof(size_t));
    archive.data_size = 16 * KILOBYTE;

    asset_archive_load(&archive, archive_path, &mem);

    /////////////////////////////////////////////////
    // Verify the archive
    /////////////////////////////////////////////////
    TEST_EQUALS(archive.header.version, ASSET_ARCHIVE_VERSION);
    TEST_EQUALS(archive.header.asset_count, asset_count);
    TEST_EQUALS(archive.header.asset_dependency_count, dependency_count);

    const AssetArchiveElement* element = asset_archive_element_find(&archive, 0);
    TEST_EQUALS(element->type, ASSET_TYPE_GENERAL);
    TEST_EQUALS(element->start, header_size);
    TEST_EQUALS(element->length, payload_a_size);
    TEST_EQUALS(element->uncompressed, payload_a_size);
    TEST_EQUALS(element->dependency_start, 0);
    TEST_EQUALS(element->dependency_count, 0);

    element = asset_archive_element_find(&archive, 1);
    TEST_EQUALS(element->type, ASSET_TYPE_GENERAL);
    TEST_EQUALS(element->start, header_size + payload_a_size);
    TEST_EQUALS(element->length, payload_b_size);
    TEST_EQUALS(element->uncompressed, payload_b_size);
    TEST_EQUALS(element->dependency_count, 0);

    // The payloads are stored unmodified
    FileBody loaded_file = {};
    loaded_file.content = (byte *) memory_get(&mem, archive_size + 1, alignof(size_t));
    file_read(archive_path, &loaded_file, 0, &mem);

    TEST_EQUALS(loaded_file.size, archive_size);
    TEST_MEMORY_EQUALS(
        loaded_file.content + asset_archive_element_find(&archive, 0)->start,
        payload_a,
        payload_a_size
    );
    TEST_MEMORY_EQUALS(
        loaded_file.content + asset_archive_element_find(&archive, 1)->start,
        payload_b,
        payload_b_size
    );

    // Asset id = archive id (0) | asset index
    TEST_EQUALS(
        ASSET_RAW_ID_FROM_ID(ASSET_ID_FROM_ARCHIVE_AND_ASSET(1, 0)),
        1
    );
    TEST_EQUALS(
        ARCHIVE_ID_FROM_ASSET_ID(ASSET_ID_FROM_ARCHIVE_AND_ASSET(0, 4)),
        4
    );

    // Cleanup
    asset_archive_close(&archive);
    buffer_free(&mem);
    file_delete(archive_path);
}

/**
 * Loading an asset into a caller provided buffer (no AMS)
 */
static void test_asset_archive_load_into_buffer() {
    const char payload[] = "Asset loaded into a provided buffer, Asset loaded into a provided buffer";
    const uint32 payload_size = (uint32) (sizeof(payload) - 1);

    const uint32 header_size = (uint32) (sizeof(int32) * 3 + sizeof(AssetArchiveElement));

    alignas(8) byte archive_buffer[4096];
    memset(archive_buffer, 0, sizeof(archive_buffer));

    // GENERAL assets are stored as LZ4 block
    const uint32 encoded_size = lz4_encode((const byte *) payload, payload_size, archive_buffer + header_size);

    byte* header = archive_buffer;
    header = write_le(header, (int32) ASSET_ARCHIVE_VERSION);
    header = write_le(header, (uint32) 1);
    header = write_le(header, (uint32) 0);

    header = write_le(header, (uint32) ASSET_TYPE_GENERAL);
    header = write_le(header, header_size);
    header = write_le(header, encoded_size);
    header = write_le(header, payload_size);
    header = write_le(header, (uint32) 0);
    header = write_le(header, (uint32) 0);

    char archive_path[PATH_MAX_LENGTH];
    relative_to_absolute("./test_asset_archive_buffer.asset", archive_path);

    FileBody archive_file = {
        header_size + encoded_size,
        archive_buffer
    };
    TEST_TRUE(file_write(archive_path, &archive_file));

    BufferMemory mem = {};
    buffer_alloc(&mem, 64 * KILOBYTE, 64 * KILOBYTE);

    AssetArchive archive = {};
    archive.data = (byte *) memory_get(&mem, 16 * KILOBYTE, alignof(size_t));
    archive.data_size = 16 * KILOBYTE;
    asset_archive_load(&archive, archive_path, &mem);

    // Temporary memory for the compressed read
    ThrdChunkMemory temp = {};
    chunk_alloc(&temp, 8, 8, 256);

    const size_t required = asset_archive_asset_buffer_size(&archive, 0);
    TEST_TRUE(required >= sizeof(Asset) + payload_size);

    // + 1 = intentionally misaligned buffer, the asset has to be aligned inside the buffer
    byte* const raw = (byte *) memory_get(&mem, required + 1, alignof(size_t));
    byte* const buffer = raw + 1;

    Asset* const asset = asset_archive_asset_load(&archive, 0, buffer, required, &temp);
    TEST_NOT_EQUALS(asset, NULL);
    TEST_TRUE((byte *) asset >= buffer);
    TEST_EQUALS((uintptr_t) asset % alignof(Asset), 0);
    TEST_TRUE(asset->self + asset->data_size <= buffer + required);
    TEST_EQUALS(asset->data_size, (int32) payload_size);
    TEST_TRUE(asset->state & ASSET_MEMORY_STATE_IN_RAM);
    TEST_MEMORY_EQUALS(asset->self, payload, payload_size);

    // Reload into the same memory
    asset->official_id = 0;
    memset(asset->self, 0, payload_size);
    TEST_EQUALS(asset_archive_asset_reload(&archive, asset, &temp, GPU_API_TYPE_SOFTWARE), ASSET_ARCHIVE_RELOAD_OK);
    TEST_MEMORY_EQUALS(asset->self, payload, payload_size);

    // The data is longer than the header claims
    archive.header.asset_element[0].uncompressed = payload_size - 1;
    asset->self[payload_size - 1] = 0xCD;
    TEST_EQUALS(asset_archive_asset_reload(&archive, asset, &temp, GPU_API_TYPE_SOFTWARE), ASSET_ARCHIVE_RELOAD_FAILED);
    TEST_EQUALS(asset->self[payload_size - 1], 0xCD);

    // The temporary read memory is released again
    TEST_EQUALS(chunk_reserve(&temp, 8), 0);

    // Cleanup
    chunk_free(&temp);
    asset_archive_close(&archive);
    buffer_free(&mem);
    file_delete(archive_path);
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main AssetArchiveTest
#endif

int main() {
    TEST_INIT(5);

    TEST_RUN(test_asset_archive);
    TEST_RUN(test_asset_archive_load_into_buffer);

    TEST_FINALIZE();

    return 0;
}
