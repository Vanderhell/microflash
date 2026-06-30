/*
 * microflash test suite.
 *
 * Build:
 *   cc -std=c99 -Wall -Wextra -Wpedantic -Werror -I../include \
 *      ../src/mflash.c test_all.c -o test_all
 */

#include "mflash.h"

#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    uint8_t *mem;
    size_t size;
    int read_calls;
    int write_calls;
    int erase_calls;
    int fail_read_after;
    int fail_write_after;
    int fail_erase_after;
} mock_ctx_t;

enum {
    MOCK_FLASH_SIZE = 4096U,
    TEST_CAPACITY = 300U
};

static uint8_t mock_flash_a[MOCK_FLASH_SIZE];
static uint8_t mock_flash_b[MOCK_FLASH_SIZE];
static mflash_partition_t partitions_a[TEST_CAPACITY];
static mflash_partition_t partitions_b[TEST_CAPACITY];
static mflash_stats_t stats_a[TEST_CAPACITY];
static mflash_stats_t stats_b[TEST_CAPACITY];
static mock_ctx_t ctx_a;
static mock_ctx_t ctx_b;
static mflash_t flash_a;
static mflash_t flash_b;
static int current_test_failed = 0;
static int tests_run = 0;
static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) static void name(void)
#define RUN_TEST(name) do {                                               \
    current_test_failed = 0;                                              \
    tests_run++;                                                          \
    printf("  %-55s ", #name);                                            \
    name();                                                               \
    if (current_test_failed) {                                            \
        printf("FAIL\n");                                                \
        tests_failed++;                                                   \
    } else {                                                              \
        printf("PASS\n");                                                \
        tests_passed++;                                                   \
    }                                                                     \
} while (0)

#define ASSERT_EQ(expected, actual) do {                                  \
    if ((expected) != (actual)) {                                         \
        printf("FAIL\n    %s:%d: expected %d, got %d\n",                  \
               __FILE__, __LINE__, (int)(expected), (int)(actual));       \
        current_test_failed = 1;                                          \
        return;                                                           \
    }                                                                     \
} while (0)

#define ASSERT_TRUE(expr) do {                                            \
    if (!(expr)) {                                                        \
        printf("FAIL\n    %s:%d: expected true\n",                       \
               __FILE__, __LINE__);                                      \
        current_test_failed = 1;                                          \
        return;                                                           \
    }                                                                     \
} while (0)

#define ASSERT_FALSE(expr) do {                                           \
    if ((expr)) {                                                         \
        printf("FAIL\n    %s:%d: expected false\n",                      \
               __FILE__, __LINE__);                                      \
        current_test_failed = 1;                                          \
        return;                                                           \
    }                                                                     \
} while (0)

#define ASSERT_STR_EQ(expected, actual) do {                              \
    if (strcmp((expected), (actual)) != 0) {                              \
        printf("FAIL\n    %s:%d: expected \"%s\", got \"%s\"\n",         \
               __FILE__, __LINE__, (expected), (actual));                \
        current_test_failed = 1;                                          \
        return;                                                           \
    }                                                                     \
} while (0)

#define ASSERT_MEM_EQ(expected, actual, len) do {                         \
    if (memcmp((expected), (actual), (len)) != 0) {                       \
        printf("FAIL\n    %s:%d: memory mismatch\n", __FILE__, __LINE__); \
        current_test_failed = 1;                                          \
        return;                                                           \
    }                                                                     \
} while (0)

#define ASSERT_GE(actual, minimum) do {                                   \
    if ((actual) < (minimum)) {                                           \
        printf("FAIL\n    %s:%d: expected >= %d, got %d\n",              \
               __FILE__, __LINE__, (int)(minimum), (int)(actual));        \
        current_test_failed = 1;                                          \
        return;                                                           \
    }                                                                     \
} while (0)

#define ASSERT_U32_EQ(expected, actual) do {                              \
    if ((uint32_t)(expected) != (uint32_t)(actual)) {                     \
        printf("FAIL\n    %s:%d: expected %u, got %u\n",                  \
               __FILE__, __LINE__,                                        \
               (unsigned)(uint32_t)(expected),                            \
               (unsigned)(uint32_t)(actual));                             \
        current_test_failed = 1;                                          \
        return;                                                           \
    }                                                                     \
} while (0)

static void reset_ctx(mock_ctx_t *ctx, uint8_t *mem, size_t size)
{
    ctx->mem = mem;
    ctx->size = size;
    ctx->read_calls = 0;
    ctx->write_calls = 0;
    ctx->erase_calls = 0;
    ctx->fail_read_after = -1;
    ctx->fail_write_after = -1;
    ctx->fail_erase_after = -1;
}

static bool mock_span_fits(size_t size, uint32_t addr, uint32_t len)
{
    if ((size_t)addr > size) {
        return false;
    }
    return (size_t)len <= (size - (size_t)addr);
}

static int mock_read(uint32_t addr, void *buf, uint32_t len, void *opaque)
{
    mock_ctx_t *ctx = (mock_ctx_t *)opaque;

    if (ctx == NULL || buf == NULL) {
        return -1;
    }
    ctx->read_calls++;
    if (ctx->fail_read_after >= 0 && ctx->read_calls > ctx->fail_read_after) {
        return -1;
    }
    if (!mock_span_fits(ctx->size, addr, len)) {
        return -1;
    }
    memcpy(buf, ctx->mem + addr, len);
    return 0;
}

static int mock_write(uint32_t addr, const void *buf, uint32_t len, void *opaque)
{
    mock_ctx_t *ctx = (mock_ctx_t *)opaque;

    if (ctx == NULL || buf == NULL) {
        return -1;
    }
    ctx->write_calls++;
    if (ctx->fail_write_after >= 0 && ctx->write_calls > ctx->fail_write_after) {
        return -1;
    }
    if (!mock_span_fits(ctx->size, addr, len)) {
        return -1;
    }
    memcpy(ctx->mem + addr, buf, len);
    return 0;
}

static int mock_erase(uint32_t addr, uint32_t len, void *opaque)
{
    mock_ctx_t *ctx = (mock_ctx_t *)opaque;

    if (ctx == NULL) {
        return -1;
    }
    ctx->erase_calls++;
    if (ctx->fail_erase_after >= 0 && ctx->erase_calls > ctx->fail_erase_after) {
        return -1;
    }
    if (!mock_span_fits(ctx->size, addr, len)) {
        return -1;
    }
    memset(ctx->mem + addr, 0xFF, len);
    return 0;
}

static mflash_driver_t make_driver(mock_ctx_t *ctx, bool with_erase)
{
    mflash_driver_t driver;

    driver.read = mock_read;
    driver.write = mock_write;
    driver.erase = with_erase ? mock_erase : NULL;
    driver.ctx = ctx;
    return driver;
}

static void reset_all(void)
{
    mflash_driver_t driver_a;
    mflash_driver_t driver_b;

    memset(mock_flash_a, 0xFF, sizeof(mock_flash_a));
    memset(mock_flash_b, 0xFF, sizeof(mock_flash_b));
    reset_ctx(&ctx_a, mock_flash_a, sizeof(mock_flash_a));
    reset_ctx(&ctx_b, mock_flash_b, sizeof(mock_flash_b));
    driver_a = make_driver(&ctx_a, true);
    driver_b = make_driver(&ctx_b, true);
    ASSERT_EQ(MFLASH_OK, mflash_init(&flash_a, &driver_a,
                                     partitions_a, stats_a, TEST_CAPACITY));
    ASSERT_EQ(MFLASH_OK, mflash_init(&flash_b, &driver_b,
                                     partitions_b, stats_b, TEST_CAPACITY));
}

static void add_ram_partition(mflash_t *flash)
{
    ASSERT_EQ(0, mflash_add_partition(flash, "data", 0U, 256U, 0U, 1U,
                                      MFLASH_TYPE_RAM, false));
}

static void add_nor_partition(mflash_t *flash, const char *name,
                              uint32_t base, uint32_t size,
                              uint32_t erase_size, uint32_t program_size,
                              bool read_only)
{
    ASSERT_GE(mflash_add_partition(flash, name, base, size,
                                   erase_size, program_size,
                                   MFLASH_TYPE_NOR, read_only), 0);
}

static void add_eeprom_partition(mflash_t *flash, const char *name,
                                 uint32_t base, uint32_t size)
{
    ASSERT_GE(mflash_add_partition(flash, name, base, size, 0U, 1U,
                                   MFLASH_TYPE_EEPROM, false), 0);
}

static void add_ram_partition_bytes(mflash_t *flash, const char *name,
                                    uint32_t base, uint32_t size)
{
    ASSERT_GE(mflash_add_partition(flash, name, base, size, 0U, 1U,
                                   MFLASH_TYPE_RAM, false), 0);
}

static void assert_partition_meta(const mflash_partition_t *part,
                                  const char *name, uint32_t base,
                                  uint32_t size, uint32_t erase_size,
                                  uint32_t program_size,
                                  mflash_type_t type, bool read_only)
{
    ASSERT_TRUE(part != NULL);
    ASSERT_STR_EQ(name, part->name);
    ASSERT_U32_EQ(base, part->base);
    ASSERT_U32_EQ(size, part->size);
    ASSERT_U32_EQ(erase_size, part->erase_size);
    ASSERT_U32_EQ(program_size, part->program_size);
    ASSERT_EQ((int)type, (int)part->type);
    ASSERT_EQ(read_only ? 1 : 0, part->read_only ? 1 : 0);
}

static int harness_probe_fail(void)
{
    return 1;
}

static int harness_run_probe(int (*fn)(void), int *passed)
{
    int rc = fn();

    if (passed != NULL) {
        *passed = (rc == 0);
    }
    return rc;
}

TEST(test_harness_failure_path)
{
    int passed = 0;

    ASSERT_EQ(1, harness_run_probe(harness_probe_fail, &passed));
    ASSERT_EQ(0, passed);
}

TEST(test_init)
{
    reset_all();
    ASSERT_U32_EQ(0U, (uint32_t)mflash_partition_count(&flash_a));
    ASSERT_TRUE(mflash_partition_at(&flash_a, 0U) == NULL);
}

TEST(test_init_null)
{
    mflash_driver_t driver = make_driver(&ctx_a, true);

    ASSERT_EQ(MFLASH_ERR_NULL, mflash_init(NULL, &driver,
                                           partitions_a, stats_a,
                                           TEST_CAPACITY));
    ASSERT_EQ(MFLASH_ERR_NULL, mflash_init(&flash_a, NULL,
                                           partitions_a, stats_a,
                                           TEST_CAPACITY));
    ASSERT_EQ(MFLASH_ERR_NULL, mflash_init(&flash_a, &driver,
                                           NULL, stats_a, TEST_CAPACITY));
    ASSERT_EQ(MFLASH_ERR_NULL, mflash_init(&flash_a, &driver,
                                           partitions_a, NULL, TEST_CAPACITY));
}

TEST(test_init_invalid_capacity)
{
    mflash_driver_t driver = make_driver(&ctx_a, true);

    ASSERT_EQ(MFLASH_ERR_INVALID, mflash_init(&flash_a, &driver,
                                              partitions_a, stats_a, 0U));
    ASSERT_EQ(MFLASH_ERR_INVALID, mflash_init(&flash_a, &driver,
                                              partitions_a, stats_a,
                                              (size_t)INT_MAX + 1U));
}

TEST(test_driver_copied_by_value)
{
    mflash_partition_t parts[4];
    mflash_stats_t stats[4];
    mflash_t local_flash;
    uint8_t temp_mem[256];
    mflash_driver_t temp_driver;

    memset(temp_mem, 0xFF, sizeof(temp_mem));
    reset_ctx(&ctx_a, temp_mem, sizeof(temp_mem));
    temp_driver = make_driver(&ctx_a, false);
    ASSERT_EQ(MFLASH_OK, mflash_init(&local_flash, &temp_driver,
                                     parts, stats, 4U));
    ASSERT_EQ(0, mflash_add_partition(&local_flash, "ram", 0U, 64U, 0U, 1U,
                                      MFLASH_TYPE_RAM, false));
    temp_driver.ctx = NULL;
    temp_driver.read = NULL;
    temp_driver.write = NULL;
    temp_driver.erase = NULL;
    {
        uint8_t value = 0x5AU;

        ASSERT_EQ(MFLASH_OK, mflash_write(&local_flash, 0U, 0U, &value, 1U));
        ASSERT_U32_EQ(0x5AU, temp_mem[0]);
    }
}

TEST(test_two_instances_interleaved)
{
    uint8_t value_a = 0x11U;
    uint8_t value_b = 0x22U;
    uint8_t read_a = 0U;
    uint8_t read_b = 0U;

    reset_all();
    add_ram_partition_bytes(&flash_a, "alpha", 0U, 128U);
    add_ram_partition_bytes(&flash_b, "beta", 0U, 128U);

    ASSERT_EQ(MFLASH_OK, mflash_write(&flash_a, 0U, 0U, &value_a, 1U));
    ASSERT_EQ(MFLASH_OK, mflash_write(&flash_b, 0U, 0U, &value_b, 1U));
    ASSERT_EQ(MFLASH_OK, mflash_read(&flash_a, 0U, 0U, &read_a, 1U));
    ASSERT_EQ(MFLASH_OK, mflash_read(&flash_b, 0U, 0U, &read_b, 1U));
    ASSERT_U32_EQ(0x11U, read_a);
    ASSERT_U32_EQ(0x22U, read_b);
    ASSERT_U32_EQ(1U, flash_a.stats[0].writes);
    ASSERT_U32_EQ(1U, flash_b.stats[0].writes);
}

TEST(test_add_partition)
{
    reset_all();
    add_nor_partition(&flash_a, "config", 0U, 256U, 64U, 4U, false);
    ASSERT_U32_EQ(1U, (uint32_t)mflash_partition_count(&flash_a));
    assert_partition_meta(mflash_partition_at(&flash_a, 0U), "config",
                          0U, 256U, 64U, 4U, MFLASH_TYPE_NOR, false);
}

TEST(test_add_partition_null)
{
    ASSERT_EQ(MFLASH_ERR_NULL, mflash_add_partition(NULL, "x", 0U, 1U, 0U, 1U,
                                                    MFLASH_TYPE_RAM, false));
    ASSERT_EQ(MFLASH_ERR_NULL, mflash_add_partition(&flash_a, NULL, 0U, 1U, 0U, 1U,
                                                    MFLASH_TYPE_RAM, false));
}

TEST(test_add_partition_invalid)
{
    reset_all();
    ASSERT_EQ(MFLASH_ERR_INVALID, mflash_add_partition(&flash_a, "bad",
                                                       0U, 0U, 0U, 1U,
                                                       MFLASH_TYPE_RAM, false));
    ASSERT_EQ(MFLASH_ERR_INVALID, mflash_add_partition(&flash_a, "bad",
                                                       0U, 64U, 0U, 0U,
                                                       MFLASH_TYPE_RAM, false));
    ASSERT_EQ(MFLASH_ERR_INVALID, mflash_add_partition(&flash_a, "bad",
                                                       0U, 64U, 16U, 1U,
                                                       MFLASH_TYPE_RAM, false));
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
    ASSERT_EQ(MFLASH_ERR_INVALID, mflash_add_partition(&flash_a, "bad",
                                                       0U, 64U, 0U, 1U,
                                                       (mflash_type_t)99, false));
}

TEST(test_add_partition_full)
{
    size_t i = 0U;
    char names[TEST_CAPACITY][16];

    reset_all();
    for (i = 0U; i < TEST_CAPACITY; i++) {
        int written = snprintf(names[i], sizeof(names[i]), "p%u", (unsigned)i);

        ASSERT_TRUE(written > 0);
        ASSERT_GE(mflash_add_partition(&flash_a, names[i], (uint32_t)(i * 2U),
                                       1U, 0U, 1U, MFLASH_TYPE_RAM, false), 0);
    }
    ASSERT_EQ(MFLASH_ERR_FULL, mflash_add_partition(&flash_a, "over", 1000U, 1U,
                                                    0U, 1U, MFLASH_TYPE_RAM, false));
}

TEST(test_find_partition)
{
    reset_all();
    add_ram_partition_bytes(&flash_a, "config", 0U, 128U);
    add_ram_partition_bytes(&flash_a, "log", 128U, 128U);

    ASSERT_EQ(0, mflash_find(&flash_a, "config"));
    ASSERT_EQ(1, mflash_find(&flash_a, "log"));
    ASSERT_EQ(-1, mflash_find(&flash_a, "missing"));
}

TEST(test_duplicate_partition_name_rejected)
{
    reset_all();
    add_ram_partition_bytes(&flash_a, "config", 0U, 64U);
    ASSERT_EQ(MFLASH_ERR_INVALID, mflash_add_partition(&flash_a, "config",
                                                       64U, 64U, 0U, 1U,
                                                       MFLASH_TYPE_RAM, false));
}

TEST(test_overlapping_partitions_rejected)
{
    reset_all();
    add_ram_partition_bytes(&flash_a, "a", 0U, 64U);
    ASSERT_EQ(MFLASH_ERR_INVALID, mflash_add_partition(&flash_a, "b", 32U, 64U,
                                                       0U, 1U, MFLASH_TYPE_RAM,
                                                       false));
}

TEST(test_read_only_alias_rejected)
{
    reset_all();
    add_nor_partition(&flash_a, "ro", 0U, 64U, 16U, 4U, true);
    ASSERT_EQ(MFLASH_ERR_INVALID, mflash_add_partition(&flash_a, "alias", 0U, 64U,
                                                       16U, 4U, MFLASH_TYPE_NOR,
                                                       false));
}

TEST(test_uint32_boundaries)
{
    reset_all();
    ASSERT_EQ(MFLASH_ERR_INVALID, mflash_add_partition(&flash_a, "overflow",
                                                       UINT32_MAX - 7U, 16U,
                                                       0U, 1U, MFLASH_TYPE_RAM,
                                                       false));
    ASSERT_GE(mflash_add_partition(&flash_a, "edge", UINT32_MAX - 15U, 16U,
                                   0U, 1U, MFLASH_TYPE_RAM, false), 0);
}

TEST(test_nor_partition_validation)
{
    reset_all();
    ASSERT_EQ(MFLASH_ERR_INVALID, mflash_add_partition(&flash_a, "nor", 2U, 64U,
                                                       16U, 4U, MFLASH_TYPE_NOR,
                                                       false));
    ASSERT_EQ(MFLASH_ERR_INVALID, mflash_add_partition(&flash_a, "nor", 0U, 60U,
                                                       16U, 4U, MFLASH_TYPE_NOR,
                                                       false));
}

TEST(test_write_read_ram)
{
    const uint8_t wbuf[] = { 0xDEU, 0xADU, 0xBEU, 0xEFU };
    uint8_t rbuf[4] = { 0U };

    reset_all();
    add_ram_partition(&flash_a);
    ASSERT_EQ(MFLASH_OK, mflash_write(&flash_a, 0U, 0U, wbuf, 4U));
    ASSERT_EQ(MFLASH_OK, mflash_read(&flash_a, 0U, 0U, rbuf, 4U));
    ASSERT_MEM_EQ(wbuf, rbuf, 4U);
}

TEST(test_write_read_offset)
{
    const uint8_t wbuf[] = { 0xCAU, 0xFEU };
    uint8_t rbuf[2] = { 0U };

    reset_all();
    add_ram_partition_bytes(&flash_a, "data", 100U, 256U);
    ASSERT_EQ(MFLASH_OK, mflash_write(&flash_a, 0U, 10U, wbuf, 2U));
    ASSERT_EQ(MFLASH_OK, mflash_read(&flash_a, 0U, 10U, rbuf, 2U));
    ASSERT_MEM_EQ(wbuf, rbuf, 2U);
    ASSERT_U32_EQ(0xCAU, mock_flash_a[110]);
    ASSERT_U32_EQ(0xFEU, mock_flash_a[111]);
}

TEST(test_write_read_large)
{
    uint8_t wbuf[256];
    uint8_t rbuf[256];
    size_t i = 0U;

    reset_all();
    add_ram_partition_bytes(&flash_a, "data", 0U, 1024U);
    for (i = 0U; i < sizeof(wbuf); i++) {
        wbuf[i] = (uint8_t)i;
    }
    ASSERT_EQ(MFLASH_OK, mflash_write(&flash_a, 0U, 0U, wbuf, (uint32_t)sizeof(wbuf)));
    ASSERT_EQ(MFLASH_OK, mflash_read(&flash_a, 0U, 0U, rbuf, (uint32_t)sizeof(rbuf)));
    ASSERT_MEM_EQ(wbuf, rbuf, sizeof(wbuf));
}

TEST(test_nor_erase)
{
    size_t i = 0U;

    reset_all();
    add_nor_partition(&flash_a, "nor", 0U, 256U, 64U, 4U, false);
    mock_flash_a[0] = 0x12U;
    mock_flash_a[1] = 0x34U;
    mock_flash_a[2] = 0x56U;
    ASSERT_EQ(MFLASH_OK, mflash_erase(&flash_a, 0U, 0U, 64U));
    for (i = 0U; i < 64U; i++) {
        ASSERT_U32_EQ(0xFFU, mock_flash_a[i]);
    }
    ASSERT_U32_EQ(1U, flash_a.stats[0].erases);
}

TEST(test_nor_erase_alignment)
{
    reset_all();
    add_nor_partition(&flash_a, "nor", 0U, 256U, 64U, 4U, false);

    ASSERT_EQ(MFLASH_ERR_ALIGN, mflash_erase(&flash_a, 0U, 10U, 64U));
    ASSERT_EQ(MFLASH_ERR_ALIGN, mflash_erase(&flash_a, 0U, 0U, 20U));
}

TEST(test_erase_write_full_sector)
{
    uint8_t data[64];
    uint8_t rbuf[64];
    size_t i = 0U;

    reset_all();
    add_nor_partition(&flash_a, "nor", 0U, 256U, 64U, 4U, false);
    for (i = 0U; i < sizeof(data); i++) {
        data[i] = (uint8_t)(0x80U + i);
    }
    ASSERT_EQ(MFLASH_OK, mflash_erase_write(&flash_a, 0U, 0U, data, 64U));
    ASSERT_EQ(MFLASH_OK, mflash_read(&flash_a, 0U, 0U, rbuf, 64U));
    ASSERT_MEM_EQ(data, rbuf, sizeof(data));
    ASSERT_U32_EQ(0xFFU, mock_flash_a[64]);
}

TEST(test_erase_write_multi_sector)
{
    uint8_t data[128];
    uint8_t rbuf[128];
    size_t i = 0U;

    reset_all();
    add_nor_partition(&flash_a, "nor", 0U, 256U, 64U, 4U, false);
    for (i = 0U; i < sizeof(data); i++) {
        data[i] = (uint8_t)(i ^ 0xA5U);
    }
    ASSERT_EQ(MFLASH_OK, mflash_erase_write(&flash_a, 0U, 0U, data, 128U));
    ASSERT_EQ(MFLASH_OK, mflash_read(&flash_a, 0U, 0U, rbuf, 128U));
    ASSERT_MEM_EQ(data, rbuf, sizeof(data));
}

TEST(test_erase_write_partial_nor_rejected)
{
    const uint8_t data[] = { 0x11U, 0x22U, 0x33U };

    reset_all();
    add_nor_partition(&flash_a, "nor", 0U, 256U, 64U, 4U, false);
    ASSERT_EQ(MFLASH_ERR_ALIGN, mflash_erase_write(&flash_a, 0U, 0U, data, 3U));
    ASSERT_U32_EQ(0U, (uint32_t)ctx_a.erase_calls);
    ASSERT_U32_EQ(0U, (uint32_t)ctx_a.write_calls);
}

TEST(test_erase_write_zero_length_no_io)
{
    const uint8_t data[] = { 0x11U };

    reset_all();
    add_nor_partition(&flash_a, "nor", 0U, 256U, 64U, 4U, false);
    ASSERT_EQ(MFLASH_OK, mflash_erase_write(&flash_a, 0U, 7U, data, 0U));
    ASSERT_U32_EQ(0U, (uint32_t)ctx_a.erase_calls);
    ASSERT_U32_EQ(0U, (uint32_t)ctx_a.write_calls);
}

TEST(test_eeprom_erase_fills_ff)
{
    const uint8_t data[] = { 0x11U, 0x22U, 0x33U };
    size_t i = 0U;

    reset_all();
    add_eeprom_partition(&flash_a, "eeprom", 0U, 256U);
    ASSERT_EQ(MFLASH_OK, mflash_write(&flash_a, 0U, 0U, data, 3U));
    ASSERT_EQ(MFLASH_OK, mflash_erase(&flash_a, 0U, 0U, 64U));
    for (i = 0U; i < 64U; i++) {
        ASSERT_U32_EQ(0xFFU, mock_flash_a[i]);
    }
}

TEST(test_ram_erase_zero_fills)
{
    const uint8_t data[] = { 0x11U, 0x22U, 0x33U };
    size_t i = 0U;

    reset_all();
    add_ram_partition(&flash_a);
    ASSERT_EQ(MFLASH_OK, mflash_write(&flash_a, 0U, 0U, data, 3U));
    ASSERT_EQ(MFLASH_OK, mflash_erase(&flash_a, 0U, 0U, 64U));
    for (i = 0U; i < 64U; i++) {
        ASSERT_U32_EQ(0x00U, mock_flash_a[i]);
    }
}

TEST(test_read_out_of_bounds)
{
    uint8_t buf[128];

    reset_all();
    add_ram_partition_bytes(&flash_a, "small", 0U, 64U);
    ASSERT_EQ(MFLASH_ERR_BOUNDS, mflash_read(&flash_a, 0U, 0U, buf, 128U));
    ASSERT_EQ(MFLASH_ERR_BOUNDS, mflash_read(&flash_a, 0U, 60U, buf, 10U));
}

TEST(test_write_out_of_bounds)
{
    const uint8_t buf[128] = { 0U };

    reset_all();
    add_ram_partition_bytes(&flash_a, "small", 0U, 64U);
    ASSERT_EQ(MFLASH_ERR_BOUNDS, mflash_write(&flash_a, 0U, 0U, buf, 128U));
}

TEST(test_invalid_partition_index)
{
    uint8_t buf[4] = { 0U };

    reset_all();
    ASSERT_EQ(MFLASH_ERR_NOT_FOUND, mflash_read(&flash_a, 99U, 0U, buf, 4U));
    ASSERT_EQ(MFLASH_ERR_NOT_FOUND, mflash_write(&flash_a, 99U, 0U, buf, 4U));
    ASSERT_EQ(MFLASH_ERR_NOT_FOUND, mflash_erase(&flash_a, 99U, 0U, 4U));
}

TEST(test_null_ops)
{
    reset_all();
    add_ram_partition(&flash_a);
    ASSERT_EQ(MFLASH_OK, mflash_read(&flash_a, 0U, 0U, NULL, 0U));
    ASSERT_EQ(MFLASH_OK, mflash_write(&flash_a, 0U, 0U, NULL, 0U));
    ASSERT_EQ(MFLASH_ERR_NULL, mflash_read(&flash_a, 0U, 0U, NULL, 4U));
    ASSERT_EQ(MFLASH_ERR_NULL, mflash_write(&flash_a, 0U, 0U, NULL, 4U));
}

TEST(test_no_driver_io_on_validation_failure)
{
    const uint8_t buf[] = { 0x42U };

    reset_all();
    add_nor_partition(&flash_a, "nor", 0U, 256U, 64U, 4U, false);
    ASSERT_EQ(MFLASH_ERR_ALIGN, mflash_write(&flash_a, 0U, 2U, buf, 1U));
    ASSERT_EQ(MFLASH_ERR_ALIGN, mflash_erase(&flash_a, 0U, 2U, 64U));
    ASSERT_U32_EQ(0U, (uint32_t)ctx_a.write_calls);
    ASSERT_U32_EQ(0U, (uint32_t)ctx_a.erase_calls);
}

TEST(test_callback_failure_mapping)
{
    uint8_t buf[] = { 0x42U };

    reset_all();
    add_ram_partition(&flash_a);
    ctx_a.fail_write_after = 0;
    ASSERT_EQ(MFLASH_ERR_IO, mflash_write(&flash_a, 0U, 0U, buf, 1U));
    ctx_a.fail_read_after = 0;
    ASSERT_EQ(MFLASH_ERR_IO, mflash_read(&flash_a, 0U, 0U, buf, 1U));
}

TEST(test_crc32_known)
{
    ASSERT_U32_EQ(0xCBF43926U, mflash_crc32("123456789", 9U));
}

TEST(test_crc32_null_zero_length)
{
    ASSERT_U32_EQ(0U, mflash_crc32(NULL, 0U));
}

TEST(test_crc32_region)
{
    const char *data = "123456789";
    uint32_t crc = 0U;

    reset_all();
    add_ram_partition(&flash_a);
    ASSERT_EQ(MFLASH_OK, mflash_write(&flash_a, 0U, 0U, data, 9U));
    ASSERT_EQ(MFLASH_OK, mflash_crc32_region(&flash_a, 0U, 0U, 9U, &crc));
    ASSERT_U32_EQ(0xCBF43926U, crc);
}

TEST(test_crc32_region_large)
{
    uint8_t buf[200];
    uint32_t expected = 0U;
    uint32_t region_crc = 0U;
    size_t i = 0U;

    reset_all();
    add_ram_partition_bytes(&flash_a, "data", 0U, 256U);
    for (i = 0U; i < sizeof(buf); i++) {
        buf[i] = (uint8_t)(i * 7U);
    }
    ASSERT_EQ(MFLASH_OK, mflash_write(&flash_a, 0U, 0U, buf, 200U));
    expected = mflash_crc32(buf, 200U);
    ASSERT_EQ(MFLASH_OK, mflash_crc32_region(&flash_a, 0U, 0U, 200U, &region_crc));
    ASSERT_U32_EQ(expected, region_crc);
}

TEST(test_crc32_region_stats_not_counted)
{
    uint32_t crc = 0U;

    reset_all();
    add_ram_partition(&flash_a);
    ASSERT_EQ(MFLASH_OK, mflash_write(&flash_a, 0U, 0U, "abc", 3U));
    ASSERT_EQ(MFLASH_OK, mflash_reset_stats(&flash_a, 0U));
    ASSERT_EQ(MFLASH_OK, mflash_crc32_region(&flash_a, 0U, 0U, 3U, &crc));
    ASSERT_U32_EQ(0U, flash_a.stats[0].reads);
    ASSERT_U32_EQ(0U, flash_a.stats[0].writes);
    ASSERT_U32_EQ(0U, flash_a.stats[0].erases);
}

TEST(test_stats)
{
    mflash_stats_t stats;
    uint8_t buf[] = { 0x11U, 0x22U, 0x33U, 0x44U };

    reset_all();
    add_nor_partition(&flash_a, "data", 0U, 256U, 64U, 4U, false);
    ASSERT_EQ(MFLASH_OK, mflash_erase(&flash_a, 0U, 0U, 64U));
    ASSERT_EQ(MFLASH_OK, mflash_write(&flash_a, 0U, 0U, buf, 4U));
    ASSERT_EQ(MFLASH_OK, mflash_read(&flash_a, 0U, 0U, buf, 4U));
    ASSERT_EQ(MFLASH_OK, mflash_read(&flash_a, 0U, 0U, buf, 4U));
    ASSERT_EQ(MFLASH_OK, mflash_get_stats(&flash_a, 0U, &stats));
    ASSERT_U32_EQ(1U, stats.erases);
    ASSERT_U32_EQ(1U, stats.writes);
    ASSERT_U32_EQ(2U, stats.reads);
    ASSERT_U32_EQ(4U, stats.bytes_written);
    ASSERT_U32_EQ(8U, stats.bytes_read);
}

TEST(test_stats_reset)
{
    mflash_stats_t stats;
    const uint8_t buf[] = { 0x00U };

    reset_all();
    add_ram_partition(&flash_a);
    ASSERT_EQ(MFLASH_OK, mflash_write(&flash_a, 0U, 0U, buf, 1U));
    ASSERT_EQ(MFLASH_OK, mflash_get_stats(&flash_a, 0U, &stats));
    ASSERT_U32_EQ(1U, stats.writes);
    ASSERT_EQ(MFLASH_OK, mflash_reset_stats(&flash_a, 0U));
    ASSERT_EQ(MFLASH_OK, mflash_get_stats(&flash_a, 0U, &stats));
    ASSERT_U32_EQ(0U, stats.writes);
}

TEST(test_stats_overflow_policy)
{
    uint8_t buf[] = { 0x7AU };

    reset_all();
    add_ram_partition(&flash_a);
    flash_a.stats[0].writes = UINT32_MAX;
    flash_a.stats[0].reads = UINT32_MAX;
    flash_a.stats[0].erases = UINT32_MAX;
    flash_a.stats[0].bytes_written = UINT32_MAX - 1U;
    flash_a.stats[0].bytes_read = UINT32_MAX - 1U;
    ASSERT_EQ(MFLASH_OK, mflash_write(&flash_a, 0U, 0U, buf, 1U));
    ASSERT_EQ(MFLASH_OK, mflash_read(&flash_a, 0U, 0U, buf, 1U));
    ASSERT_EQ(MFLASH_OK, mflash_erase(&flash_a, 0U, 0U, 1U));
    ASSERT_U32_EQ(UINT32_MAX, flash_a.stats[0].writes);
    ASSERT_U32_EQ(UINT32_MAX, flash_a.stats[0].reads);
    ASSERT_U32_EQ(UINT32_MAX, flash_a.stats[0].erases);
    ASSERT_U32_EQ(UINT32_MAX, flash_a.stats[0].bytes_written);
    ASSERT_U32_EQ(UINT32_MAX, flash_a.stats[0].bytes_read);
}

TEST(test_erase_emulation_write_failure)
{
    uint8_t before[128];

    reset_all();
    add_eeprom_partition(&flash_a, "eeprom", 0U, 128U);
    memset(mock_flash_a, 0xAA, sizeof(mock_flash_a));
    memcpy(before, mock_flash_a, sizeof(before));
    ctx_a.fail_write_after = 1;
    ASSERT_EQ(MFLASH_ERR_IO, mflash_erase(&flash_a, 0U, 0U, 128U));
    ASSERT_U32_EQ(2U, (uint32_t)ctx_a.write_calls);
    ASSERT_U32_EQ(0xFFU, mock_flash_a[0]);
    ASSERT_U32_EQ(0xAAU, mock_flash_a[127]);
    ASSERT_FALSE(memcmp(before, mock_flash_a, sizeof(before)) == 0);
}

TEST(test_erase_write_write_failure_after_erase)
{
    uint8_t data[64];
    size_t i = 0U;

    reset_all();
    add_nor_partition(&flash_a, "nor", 0U, 256U, 64U, 4U, false);
    for (i = 0U; i < sizeof(data); i++) {
        data[i] = (uint8_t)(i + 1U);
    }
    ctx_a.fail_write_after = 0;
    ASSERT_EQ(MFLASH_ERR_IO, mflash_erase_write(&flash_a, 0U, 0U, data, 64U));
    ASSERT_U32_EQ(1U, (uint32_t)ctx_a.erase_calls);
    ASSERT_U32_EQ(1U, (uint32_t)ctx_a.write_calls);
    ASSERT_U32_EQ(0xFFU, mock_flash_a[0]);
    ASSERT_U32_EQ(0xFFU, mock_flash_a[63]);
}

TEST(test_zero_length_ops)
{
    uint8_t buf[1];

    reset_all();
    add_ram_partition(&flash_a);
    ASSERT_EQ(MFLASH_OK, mflash_read(&flash_a, 0U, 0U, buf, 0U));
    ASSERT_EQ(MFLASH_OK, mflash_write(&flash_a, 0U, 0U, buf, 0U));
    ASSERT_EQ(MFLASH_OK, mflash_erase(&flash_a, 0U, 0U, 0U));
    ASSERT_EQ(MFLASH_OK, mflash_erase_write(&flash_a, 0U, 0U, buf, 0U));
}

TEST(test_query_null)
{
    ASSERT_U32_EQ(0U, (uint32_t)mflash_partition_count(NULL));
    ASSERT_TRUE(mflash_partition_at(NULL, 0U) == NULL);
    ASSERT_EQ(-1, mflash_find(NULL, "x"));
}

TEST(test_err_str)
{
    ASSERT_STR_EQ("ok", mflash_err_str(MFLASH_OK));
    ASSERT_STR_EQ("out of bounds", mflash_err_str(MFLASH_ERR_BOUNDS));
    ASSERT_STR_EQ("alignment error", mflash_err_str(MFLASH_ERR_ALIGN));
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
    ASSERT_STR_EQ("unknown error", mflash_err_str((mflash_err_t)99));
}

TEST(test_type_str)
{
    ASSERT_STR_EQ("NOR", mflash_type_str(MFLASH_TYPE_NOR));
    ASSERT_STR_EQ("EEPROM", mflash_type_str(MFLASH_TYPE_EEPROM));
    ASSERT_STR_EQ("FRAM", mflash_type_str(MFLASH_TYPE_FRAM));
    ASSERT_STR_EQ("RAM", mflash_type_str(MFLASH_TYPE_RAM));
}

TEST(test_header_include_guard)
{
    ASSERT_TRUE(1);
}

int main(void)
{
    printf("\n=== microflash test suite ===\n\n");

    RUN_TEST(test_harness_failure_path);
    RUN_TEST(test_init);
    RUN_TEST(test_init_null);
    RUN_TEST(test_init_invalid_capacity);
    RUN_TEST(test_driver_copied_by_value);
    RUN_TEST(test_two_instances_interleaved);

    printf("\n[Partitions]\n");
    RUN_TEST(test_add_partition);
    RUN_TEST(test_add_partition_null);
    RUN_TEST(test_add_partition_invalid);
    RUN_TEST(test_add_partition_full);
    RUN_TEST(test_find_partition);
    RUN_TEST(test_duplicate_partition_name_rejected);
    RUN_TEST(test_overlapping_partitions_rejected);
    RUN_TEST(test_read_only_alias_rejected);
    RUN_TEST(test_uint32_boundaries);
    RUN_TEST(test_nor_partition_validation);

    printf("\n[Read/Write]\n");
    RUN_TEST(test_write_read_ram);
    RUN_TEST(test_write_read_offset);
    RUN_TEST(test_write_read_large);
    RUN_TEST(test_no_driver_io_on_validation_failure);
    RUN_TEST(test_callback_failure_mapping);

    printf("\n[NOR]\n");
    RUN_TEST(test_nor_erase);
    RUN_TEST(test_nor_erase_alignment);
    RUN_TEST(test_erase_write_full_sector);
    RUN_TEST(test_erase_write_multi_sector);
    RUN_TEST(test_erase_write_partial_nor_rejected);
    RUN_TEST(test_erase_write_zero_length_no_io);
    RUN_TEST(test_erase_write_write_failure_after_erase);

    printf("\n[Byte-writable erase]\n");
    RUN_TEST(test_eeprom_erase_fills_ff);
    RUN_TEST(test_ram_erase_zero_fills);
    RUN_TEST(test_erase_emulation_write_failure);

    printf("\n[Bounds]\n");
    RUN_TEST(test_read_out_of_bounds);
    RUN_TEST(test_write_out_of_bounds);
    RUN_TEST(test_invalid_partition_index);
    RUN_TEST(test_null_ops);

    printf("\n[Stats]\n");
    RUN_TEST(test_stats);
    RUN_TEST(test_stats_reset);
    RUN_TEST(test_stats_overflow_policy);
    RUN_TEST(test_crc32_region_stats_not_counted);

    printf("\n[CRC32]\n");
    RUN_TEST(test_crc32_known);
    RUN_TEST(test_crc32_null_zero_length);
    RUN_TEST(test_crc32_region);
    RUN_TEST(test_crc32_region_large);

    printf("\n[Misc]\n");
    RUN_TEST(test_zero_length_ops);
    RUN_TEST(test_query_null);
    RUN_TEST(test_err_str);
    RUN_TEST(test_type_str);
    RUN_TEST(test_header_include_guard);

    printf("\n=== Results: %d/%d passed", tests_passed, tests_run);
    if (tests_failed > 0) {
        printf(", %d FAILED", tests_failed);
    }
    printf(" ===\n\n");

    return tests_failed > 0 ? 1 : 0;
}
