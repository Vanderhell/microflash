/*
 * microflash test suite.
 *
 * Build: gcc -std=c99 -Wall -Wextra -I../include ../src/mflash.c test_all.c -o test_all
 */

#include "mflash.h"
#include <stdio.h>
#include <string.h>

/* ── Test framework ────────────────────────────────────────────────────── */

static int tests_run = 0, tests_passed = 0, tests_failed = 0;

#define TEST(name) static void name(void)
#define RUN_TEST(name) do {                                     \
    tests_run++;                                                \
    printf("  %-55s ", #name);                                  \
    name();                                                     \
    printf("PASS\n");                                           \
    tests_passed++;                                             \
} while (0)

#define ASSERT_EQ(expected, actual) do {                        \
    if ((expected) != (actual)) {                               \
        printf("FAIL\n    %s:%d: expected %d, got %d\n",       \
               __FILE__, __LINE__, (int)(expected), (int)(actual)); \
        tests_failed++; return;                                 \
    }                                                           \
} while (0)

#define ASSERT_TRUE(expr) do {                                  \
    if (!(expr)) {                                              \
        printf("FAIL\n    %s:%d: expected true\n",              \
               __FILE__, __LINE__);                             \
        tests_failed++; return;                                 \
    }                                                           \
} while (0)

#define ASSERT_FALSE(expr) do {                                 \
    if ((expr)) {                                               \
        printf("FAIL\n    %s:%d: expected false\n",             \
               __FILE__, __LINE__);                             \
        tests_failed++; return;                                 \
    }                                                           \
} while (0)

#define ASSERT_STR_EQ(expected, actual) do {                    \
    if (strcmp((expected), (actual)) != 0) {                     \
        printf("FAIL\n    %s:%d: expected \"%s\", got \"%s\"\n",\
               __FILE__, __LINE__, (expected), (actual));       \
        tests_failed++; return;                                 \
    }                                                           \
} while (0)

#define ASSERT_MEM_EQ(expected, actual, len) do {               \
    if (memcmp((expected), (actual), (len)) != 0) {              \
        printf("FAIL\n    %s:%d: memory mismatch\n",            \
               __FILE__, __LINE__);                             \
        tests_failed++; return;                                 \
    }                                                           \
} while (0)

#define ASSERT_GE(val, minimum) do {                            \
    if ((int)(val) < (int)(minimum)) {                          \
        printf("FAIL\n    %s:%d: %d < %d\n",                   \
               __FILE__, __LINE__, (int)(val), (int)(minimum)); \
        tests_failed++; return;                                 \
    }                                                           \
} while (0)

/* ── Mock storage (simulates 4 KB flash) ───────────────────────────────── */

#define MOCK_FLASH_SIZE 4096
static uint8_t mock_flash[MOCK_FLASH_SIZE];
static bool io_fail = false;

static int mock_read(uint32_t addr, void *buf, uint32_t len, void *ctx)
{
    (void)ctx;
    if (io_fail) return -1;
    if (addr + len > MOCK_FLASH_SIZE) return -1;
    memcpy(buf, mock_flash + addr, len);
    return 0;
}

static int mock_write(uint32_t addr, const void *buf, uint32_t len, void *ctx)
{
    (void)ctx;
    if (io_fail) return -1;
    if (addr + len > MOCK_FLASH_SIZE) return -1;
    memcpy(mock_flash + addr, buf, len);
    return 0;
}

static int mock_erase(uint32_t addr, uint32_t len, void *ctx)
{
    (void)ctx;
    if (io_fail) return -1;
    if (addr + len > MOCK_FLASH_SIZE) return -1;
    memset(mock_flash + addr, 0xFF, len);
    return 0;
}

static const mflash_driver_t mock_driver = {
    .read  = mock_read,
    .write = mock_write,
    .erase = mock_erase,
    .ctx   = NULL,
};

/* No-erase driver (for EEPROM/FRAM simulation) */
static const mflash_driver_t mock_driver_no_erase = {
    .read  = mock_read,
    .write = mock_write,
    .erase = NULL,
    .ctx   = NULL,
};

/* ── Setup ─────────────────────────────────────────────────────────────── */

static mflash_t fl;

static void reset_all(void)
{
    io_fail = false;
    memset(mock_flash, 0xFF, sizeof(mock_flash));
    memset(&fl, 0, sizeof(fl));
    mflash_init(&fl, &mock_driver);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Tests: Init
 * ═══════════════════════════════════════════════════════════════════════════ */

TEST(test_init) {
    reset_all();
    ASSERT_EQ(0, mflash_partition_count(&fl));
}

TEST(test_init_null) {
    ASSERT_EQ(MFLASH_ERR_NULL, mflash_init(NULL, &mock_driver));
    ASSERT_EQ(MFLASH_ERR_NULL, mflash_init(&fl, NULL));
}

TEST(test_init_null_read_write) {
    mflash_driver_t bad = { .read = NULL, .write = mock_write, .erase = NULL, .ctx = NULL };
    ASSERT_EQ(MFLASH_ERR_NULL, mflash_init(&fl, &bad));
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Tests: Partitions
 * ═══════════════════════════════════════════════════════════════════════════ */

TEST(test_add_partition) {
    reset_all();
    int idx = mflash_add_partition(&fl, "config", 0, 1024, 256,
                                    MFLASH_TYPE_NOR, false);
    ASSERT_EQ(0, idx);
    ASSERT_EQ(1, mflash_partition_count(&fl));

    const mflash_partition_t *p = mflash_partition_at(&fl, 0);
    ASSERT_TRUE(p != NULL);
    ASSERT_STR_EQ("config", p->name);
    ASSERT_EQ(0, (int)p->base);
    ASSERT_EQ(1024, (int)p->size);
    ASSERT_EQ(256, (int)p->sector_size);
    ASSERT_FALSE(p->read_only);
}

TEST(test_add_multiple_partitions) {
    reset_all();
    mflash_add_partition(&fl, "config", 0, 1024, 256, MFLASH_TYPE_NOR, false);
    mflash_add_partition(&fl, "log", 1024, 2048, 256, MFLASH_TYPE_NOR, false);
    mflash_add_partition(&fl, "boot", 3072, 256, 0, MFLASH_TYPE_RAM, false);
    ASSERT_EQ(3, mflash_partition_count(&fl));
}

TEST(test_add_partition_null) {
    reset_all();
    ASSERT_EQ(MFLASH_ERR_NULL, mflash_add_partition(NULL, "x", 0, 1024, 256, MFLASH_TYPE_NOR, false));
    ASSERT_EQ(MFLASH_ERR_NULL, mflash_add_partition(&fl, NULL, 0, 1024, 256, MFLASH_TYPE_NOR, false));
}

TEST(test_add_partition_invalid) {
    reset_all();
    /* Zero size */
    ASSERT_EQ(MFLASH_ERR_INVALID, mflash_add_partition(&fl, "bad", 0, 0, 256, MFLASH_TYPE_NOR, false));
    /* NOR with no sector size */
    ASSERT_EQ(MFLASH_ERR_INVALID, mflash_add_partition(&fl, "bad", 0, 1024, 0, MFLASH_TYPE_NOR, false));
}

TEST(test_add_partition_full) {
    reset_all();
    for (int i = 0; i < MFLASH_MAX_PARTITIONS; i++) {
        ASSERT_GE(mflash_add_partition(&fl, "p", 0, 256, 0, MFLASH_TYPE_RAM, false), 0);
    }
    ASSERT_EQ(MFLASH_ERR_FULL, mflash_add_partition(&fl, "over", 0, 256, 0, MFLASH_TYPE_RAM, false));
}

TEST(test_find_partition) {
    reset_all();
    mflash_add_partition(&fl, "config", 0, 1024, 256, MFLASH_TYPE_NOR, false);
    mflash_add_partition(&fl, "log", 1024, 2048, 256, MFLASH_TYPE_NOR, false);

    ASSERT_EQ(0, mflash_find(&fl, "config"));
    ASSERT_EQ(1, mflash_find(&fl, "log"));
    ASSERT_EQ(-1, mflash_find(&fl, "missing"));
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Tests: Read / Write (RAM type, no erase needed)
 * ═══════════════════════════════════════════════════════════════════════════ */

TEST(test_write_read_ram) {
    reset_all();
    mflash_add_partition(&fl, "data", 0, 256, 0, MFLASH_TYPE_RAM, false);

    uint8_t wbuf[] = { 0xDE, 0xAD, 0xBE, 0xEF };
    ASSERT_EQ(MFLASH_OK, mflash_write(&fl, 0, 0, wbuf, 4));

    uint8_t rbuf[4] = {0};
    ASSERT_EQ(MFLASH_OK, mflash_read(&fl, 0, 0, rbuf, 4));
    ASSERT_MEM_EQ(wbuf, rbuf, 4);
}

TEST(test_write_read_offset) {
    reset_all();
    mflash_add_partition(&fl, "data", 100, 256, 0, MFLASH_TYPE_RAM, false);

    uint8_t wbuf[] = { 0xCA, 0xFE };
    /* Write at offset 10 within partition → absolute addr 110 */
    ASSERT_EQ(MFLASH_OK, mflash_write(&fl, 0, 10, wbuf, 2));

    uint8_t rbuf[2] = {0};
    ASSERT_EQ(MFLASH_OK, mflash_read(&fl, 0, 10, rbuf, 2));
    ASSERT_MEM_EQ(wbuf, rbuf, 2);

    /* Verify it's at the right absolute address */
    ASSERT_EQ(0xCA, mock_flash[110]);
    ASSERT_EQ(0xFE, mock_flash[111]);
}

TEST(test_write_read_large) {
    reset_all();
    mflash_add_partition(&fl, "data", 0, 1024, 0, MFLASH_TYPE_RAM, false);

    uint8_t wbuf[256];
    for (int i = 0; i < 256; i++) wbuf[i] = (uint8_t)i;

    ASSERT_EQ(MFLASH_OK, mflash_write(&fl, 0, 0, wbuf, 256));

    uint8_t rbuf[256] = {0};
    ASSERT_EQ(MFLASH_OK, mflash_read(&fl, 0, 0, rbuf, 256));
    ASSERT_MEM_EQ(wbuf, rbuf, 256);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Tests: NOR flash erase + write
 * ═══════════════════════════════════════════════════════════════════════════ */

TEST(test_nor_erase) {
    reset_all();
    mflash_add_partition(&fl, "nor", 0, 1024, 256, MFLASH_TYPE_NOR, false);

    /* Write some data directly */
    mock_flash[0] = 0x12; mock_flash[1] = 0x34; mock_flash[2] = 0x56;

    /* Erase first sector */
    ASSERT_EQ(MFLASH_OK, mflash_erase(&fl, 0, 0, 256));

    /* Verify erased to 0xFF */
    for (int i = 0; i < 256; i++) {
        ASSERT_EQ(0xFF, mock_flash[i]);
    }
}

TEST(test_nor_erase_alignment) {
    reset_all();
    mflash_add_partition(&fl, "nor", 0, 1024, 256, MFLASH_TYPE_NOR, false);

    /* Unaligned erase should fail */
    ASSERT_EQ(MFLASH_ERR_ALIGN, mflash_erase(&fl, 0, 10, 256));
    ASSERT_EQ(MFLASH_ERR_ALIGN, mflash_erase(&fl, 0, 0, 100));
}

TEST(test_erase_write) {
    reset_all();
    mflash_add_partition(&fl, "nor", 0, 1024, 256, MFLASH_TYPE_NOR, false);

    uint8_t data[] = { 0xAB, 0xCD, 0xEF };
    ASSERT_EQ(MFLASH_OK, mflash_erase_write(&fl, 0, 0, data, 3));

    uint8_t rbuf[3] = {0};
    mflash_read(&fl, 0, 0, rbuf, 3);
    ASSERT_MEM_EQ(data, rbuf, 3);

    /* Verify rest of sector is 0xFF */
    ASSERT_EQ(0xFF, mock_flash[3]);
}

TEST(test_eeprom_erase_fills_ff) {
    reset_all();
    mflash_init(&fl, &mock_driver_no_erase);
    mflash_add_partition(&fl, "eeprom", 0, 256, 0, MFLASH_TYPE_EEPROM, false);

    /* Write data */
    uint8_t data[] = { 0x11, 0x22, 0x33 };
    mflash_write(&fl, 0, 0, data, 3);

    /* Erase (should fill with 0xFF via write, not use driver erase) */
    ASSERT_EQ(MFLASH_OK, mflash_erase(&fl, 0, 0, 64));
    for (int i = 0; i < 64; i++) {
        ASSERT_EQ(0xFF, mock_flash[i]);
    }
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Tests: Bounds checking
 * ═══════════════════════════════════════════════════════════════════════════ */

TEST(test_read_out_of_bounds) {
    reset_all();
    mflash_add_partition(&fl, "small", 0, 64, 0, MFLASH_TYPE_RAM, false);

    uint8_t buf[128];
    ASSERT_EQ(MFLASH_ERR_BOUNDS, mflash_read(&fl, 0, 0, buf, 128));
    ASSERT_EQ(MFLASH_ERR_BOUNDS, mflash_read(&fl, 0, 60, buf, 10));
}

TEST(test_write_out_of_bounds) {
    reset_all();
    mflash_add_partition(&fl, "small", 0, 64, 0, MFLASH_TYPE_RAM, false);

    uint8_t buf[128] = {0};
    ASSERT_EQ(MFLASH_ERR_BOUNDS, mflash_write(&fl, 0, 0, buf, 128));
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Tests: Read-only
 * ═══════════════════════════════════════════════════════════════════════════ */

TEST(test_read_only) {
    reset_all();
    mflash_add_partition(&fl, "ro", 0, 256, 0, MFLASH_TYPE_RAM, true);

    uint8_t buf[] = { 0x42 };
    ASSERT_EQ(MFLASH_ERR_INVALID, mflash_write(&fl, 0, 0, buf, 1));
    ASSERT_EQ(MFLASH_ERR_INVALID, mflash_erase(&fl, 0, 0, 256));

    /* Read still works */
    uint8_t rbuf[1];
    ASSERT_EQ(MFLASH_OK, mflash_read(&fl, 0, 0, rbuf, 1));
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Tests: IO failure
 * ═══════════════════════════════════════════════════════════════════════════ */

TEST(test_io_failure_read) {
    reset_all();
    mflash_add_partition(&fl, "data", 0, 256, 0, MFLASH_TYPE_RAM, false);
    io_fail = true;

    uint8_t buf[4];
    ASSERT_EQ(MFLASH_ERR_IO, mflash_read(&fl, 0, 0, buf, 4));
}

TEST(test_io_failure_write) {
    reset_all();
    mflash_add_partition(&fl, "data", 0, 256, 0, MFLASH_TYPE_RAM, false);
    io_fail = true;

    uint8_t buf[] = { 0x42 };
    ASSERT_EQ(MFLASH_ERR_IO, mflash_write(&fl, 0, 0, buf, 1));
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Tests: Stats
 * ═══════════════════════════════════════════════════════════════════════════ */

TEST(test_stats) {
    reset_all();
    mflash_add_partition(&fl, "data", 0, 1024, 256, MFLASH_TYPE_NOR, false);

    uint8_t buf[4] = { 0x11, 0x22, 0x33, 0x44 };
    mflash_erase(&fl, 0, 0, 256);
    mflash_write(&fl, 0, 0, buf, 4);
    mflash_read(&fl, 0, 0, buf, 4);
    mflash_read(&fl, 0, 0, buf, 4);

    mflash_stats_t stats;
    ASSERT_EQ(MFLASH_OK, mflash_get_stats(&fl, 0, &stats));
    ASSERT_EQ(1, (int)stats.erases);
    ASSERT_EQ(1, (int)stats.writes);
    ASSERT_EQ(2, (int)stats.reads);
    ASSERT_EQ(4, (int)stats.bytes_written);
    ASSERT_EQ(8, (int)stats.bytes_read);
}

TEST(test_stats_reset) {
    reset_all();
    mflash_add_partition(&fl, "data", 0, 256, 0, MFLASH_TYPE_RAM, false);

    uint8_t buf[1] = {0};
    mflash_write(&fl, 0, 0, buf, 1);

    mflash_stats_t stats;
    mflash_get_stats(&fl, 0, &stats);
    ASSERT_EQ(1, (int)stats.writes);

    mflash_reset_stats(&fl, 0);
    mflash_get_stats(&fl, 0, &stats);
    ASSERT_EQ(0, (int)stats.writes);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Tests: CRC32
 * ═══════════════════════════════════════════════════════════════════════════ */

TEST(test_crc32_known) {
    uint32_t crc = mflash_crc32("123456789", 9);
    ASSERT_EQ((int)0xCBF43926U, (int)crc);
}

TEST(test_crc32_region) {
    reset_all();
    mflash_add_partition(&fl, "data", 0, 256, 0, MFLASH_TYPE_RAM, false);

    const char *data = "123456789";
    mflash_write(&fl, 0, 0, data, 9);

    uint32_t crc;
    ASSERT_EQ(MFLASH_OK, mflash_crc32_region(&fl, 0, 0, 9, &crc));
    ASSERT_EQ((int)0xCBF43926U, (int)crc);
}

TEST(test_crc32_region_large) {
    reset_all();
    mflash_add_partition(&fl, "data", 0, 256, 0, MFLASH_TYPE_RAM, false);

    /* Write 200 bytes, compute CRC in-memory and via region */
    uint8_t buf[200];
    for (int i = 0; i < 200; i++) buf[i] = (uint8_t)(i * 7);
    mflash_write(&fl, 0, 0, buf, 200);

    uint32_t expected = mflash_crc32(buf, 200);
    uint32_t region_crc;
    mflash_crc32_region(&fl, 0, 0, 200, &region_crc);
    ASSERT_EQ((int)expected, (int)region_crc);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Tests: Real-world scenario
 * ═══════════════════════════════════════════════════════════════════════════ */

TEST(test_full_scenario) {
    reset_all();

    /* Partition layout like a real device */
    int cfg_part = mflash_add_partition(&fl, "config", 0, 256, 256,
                                         MFLASH_TYPE_NOR, false);
    int log_part = mflash_add_partition(&fl, "log", 256, 2048, 256,
                                         MFLASH_TYPE_NOR, false);
    int boot_part = mflash_add_partition(&fl, "boot", 3072, 32, 0,
                                          MFLASH_TYPE_RAM, false);
    ASSERT_EQ(0, cfg_part);
    ASSERT_EQ(1, log_part);
    ASSERT_EQ(2, boot_part);

    /* Write config */
    uint8_t cfg_data[] = "mqtt_host=broker.local";
    mflash_erase_write(&fl, (uint8_t)cfg_part, 0, cfg_data, sizeof(cfg_data));

    /* Write boot record */
    uint32_t boot_magic = 0x424F4F54U;
    mflash_write(&fl, (uint8_t)boot_part, 0, &boot_magic, 4);

    /* Read back config */
    char rbuf[32] = {0};
    mflash_read(&fl, (uint8_t)cfg_part, 0, rbuf, sizeof(cfg_data));
    ASSERT_STR_EQ("mqtt_host=broker.local", rbuf);

    /* Read back boot magic */
    uint32_t read_magic = 0;
    mflash_read(&fl, (uint8_t)boot_part, 0, &read_magic, 4);
    ASSERT_EQ((int)0x424F4F54U, (int)read_magic);

    /* CRC of config region */
    uint32_t crc;
    mflash_crc32_region(&fl, (uint8_t)cfg_part, 0, sizeof(cfg_data), &crc);
    ASSERT_EQ((int)mflash_crc32(cfg_data, sizeof(cfg_data)), (int)crc);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Tests: Edge cases and strings
 * ═══════════════════════════════════════════════════════════════════════════ */

TEST(test_zero_length_ops) {
    reset_all();
    mflash_add_partition(&fl, "data", 0, 256, 0, MFLASH_TYPE_RAM, false);

    uint8_t buf[1];
    ASSERT_EQ(MFLASH_OK, mflash_read(&fl, 0, 0, buf, 0));
    ASSERT_EQ(MFLASH_OK, mflash_write(&fl, 0, 0, buf, 0));
    ASSERT_EQ(MFLASH_OK, mflash_erase(&fl, 0, 0, 0));
}

TEST(test_invalid_partition_index) {
    reset_all();
    uint8_t buf[4];
    ASSERT_EQ(MFLASH_ERR_NOT_FOUND, mflash_read(&fl, 99, 0, buf, 4));
    ASSERT_EQ(MFLASH_ERR_NOT_FOUND, mflash_write(&fl, 99, 0, buf, 4));
    ASSERT_EQ(MFLASH_ERR_NOT_FOUND, mflash_erase(&fl, 99, 0, 4));
}

TEST(test_null_ops) {
    reset_all();
    mflash_add_partition(&fl, "data", 0, 256, 0, MFLASH_TYPE_RAM, false);
    ASSERT_EQ(MFLASH_ERR_NULL, mflash_read(&fl, 0, 0, NULL, 4));
    ASSERT_EQ(MFLASH_ERR_NULL, mflash_write(&fl, 0, 0, NULL, 4));
}

TEST(test_err_str) {
    ASSERT_STR_EQ("ok",               mflash_err_str(MFLASH_OK));
    ASSERT_STR_EQ("out of bounds",    mflash_err_str(MFLASH_ERR_BOUNDS));
    ASSERT_STR_EQ("alignment error",  mflash_err_str(MFLASH_ERR_ALIGN));
    ASSERT_STR_EQ("erase required",   mflash_err_str(MFLASH_ERR_ERASE));
    ASSERT_STR_EQ("unknown error",    mflash_err_str((mflash_err_t)99));
}

TEST(test_type_str) {
    ASSERT_STR_EQ("NOR",    mflash_type_str(MFLASH_TYPE_NOR));
    ASSERT_STR_EQ("EEPROM", mflash_type_str(MFLASH_TYPE_EEPROM));
    ASSERT_STR_EQ("FRAM",   mflash_type_str(MFLASH_TYPE_FRAM));
    ASSERT_STR_EQ("RAM",    mflash_type_str(MFLASH_TYPE_RAM));
}

TEST(test_query_null) {
    ASSERT_EQ(0, mflash_partition_count(NULL));
    ASSERT_TRUE(mflash_partition_at(NULL, 0) == NULL);
    ASSERT_EQ(-1, mflash_find(NULL, "x"));
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Main
 * ═══════════════════════════════════════════════════════════════════════════ */

int main(void) {
    printf("\n=== microflash test suite ===\n\n");

    printf("[Init]\n");
    RUN_TEST(test_init);
    RUN_TEST(test_init_null);
    RUN_TEST(test_init_null_read_write);

    printf("\n[Partitions]\n");
    RUN_TEST(test_add_partition);
    RUN_TEST(test_add_multiple_partitions);
    RUN_TEST(test_add_partition_null);
    RUN_TEST(test_add_partition_invalid);
    RUN_TEST(test_add_partition_full);
    RUN_TEST(test_find_partition);

    printf("\n[Read/Write - RAM]\n");
    RUN_TEST(test_write_read_ram);
    RUN_TEST(test_write_read_offset);
    RUN_TEST(test_write_read_large);

    printf("\n[NOR Flash]\n");
    RUN_TEST(test_nor_erase);
    RUN_TEST(test_nor_erase_alignment);
    RUN_TEST(test_erase_write);
    RUN_TEST(test_eeprom_erase_fills_ff);

    printf("\n[Bounds Checking]\n");
    RUN_TEST(test_read_out_of_bounds);
    RUN_TEST(test_write_out_of_bounds);

    printf("\n[Read-only]\n");
    RUN_TEST(test_read_only);

    printf("\n[IO Failure]\n");
    RUN_TEST(test_io_failure_read);
    RUN_TEST(test_io_failure_write);

    printf("\n[Stats]\n");
    RUN_TEST(test_stats);
    RUN_TEST(test_stats_reset);

    printf("\n[CRC32]\n");
    RUN_TEST(test_crc32_known);
    RUN_TEST(test_crc32_region);
    RUN_TEST(test_crc32_region_large);

    printf("\n[Full Scenario]\n");
    RUN_TEST(test_full_scenario);

    printf("\n[Edge Cases]\n");
    RUN_TEST(test_zero_length_ops);
    RUN_TEST(test_invalid_partition_index);
    RUN_TEST(test_null_ops);
    RUN_TEST(test_err_str);
    RUN_TEST(test_type_str);
    RUN_TEST(test_query_null);

    printf("\n=== Results: %d/%d passed", tests_passed, tests_run);
    if (tests_failed > 0) printf(", %d FAILED", tests_failed);
    printf(" ===\n\n");

    return tests_failed > 0 ? 1 : 0;
}
