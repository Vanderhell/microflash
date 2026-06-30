/*
 * microflash - Unified flash abstraction layer for embedded systems.
 *
 * Common storage interface for NOR flash, EEPROM, FRAM, and RAM.
 * Provides partitions, read/write/erase, CRC, and statistics.
 *
 * C99 - Zero dependencies - Zero allocations - Portable
 *
 * SPDX-License-Identifier: MIT
 * https://github.com/Vanderhell/microflash
 */

#ifndef MICROFLASH_MFLASH_H_INCLUDED
#define MICROFLASH_MFLASH_H_INCLUDED

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    MFLASH_OK = 0,
    MFLASH_ERR_NULL = -1,
    MFLASH_ERR_IO = -2,
    MFLASH_ERR_BOUNDS = -3,
    MFLASH_ERR_ALIGN = -4,
    MFLASH_ERR_FULL = -5,
    MFLASH_ERR_NOT_FOUND = -6,
    MFLASH_ERR_INVALID = -7
} mflash_err_t;

const char *mflash_err_str(mflash_err_t err);

typedef enum {
    MFLASH_TYPE_NOR = 0,
    MFLASH_TYPE_EEPROM = 1,
    MFLASH_TYPE_FRAM = 2,
    MFLASH_TYPE_RAM = 3
} mflash_type_t;

const char *mflash_type_str(mflash_type_t type);

typedef struct {
    int (*read)(uint32_t addr, void *buf, uint32_t len, void *ctx);
    int (*write)(uint32_t addr, const void *buf, uint32_t len, void *ctx);
    int (*erase)(uint32_t addr, uint32_t len, void *ctx);
    void *ctx;
} mflash_driver_t;

typedef struct {
    const char *name;
    uint32_t base;
    uint32_t size;
    uint32_t erase_size;
    uint32_t program_size;
    mflash_type_t type;
    bool read_only;
} mflash_partition_t;

typedef struct {
    uint32_t reads;
    uint32_t writes;
    uint32_t erases;
    uint32_t bytes_read;
    uint32_t bytes_written;
} mflash_stats_t;

typedef struct {
    mflash_driver_t driver;
    mflash_partition_t *partitions;
    mflash_stats_t *stats;
    size_t capacity;
    size_t count;
} mflash_t;

mflash_err_t mflash_init(mflash_t *flash, const mflash_driver_t *driver,
                         mflash_partition_t *partitions,
                         mflash_stats_t *stats, size_t capacity);

int mflash_add_partition(mflash_t *flash, const char *name,
                         uint32_t base, uint32_t size,
                         uint32_t erase_size, uint32_t program_size,
                         mflash_type_t type, bool read_only);

int mflash_find(const mflash_t *flash, const char *name);
const mflash_partition_t *mflash_partition_at(const mflash_t *flash,
                                              size_t index);
size_t mflash_partition_count(const mflash_t *flash);

mflash_err_t mflash_read(const mflash_t *flash, size_t part,
                         uint32_t offset, void *buf, uint32_t len);
mflash_err_t mflash_write(const mflash_t *flash, size_t part,
                          uint32_t offset, const void *buf, uint32_t len);
mflash_err_t mflash_erase(mflash_t *flash, size_t part,
                          uint32_t offset, uint32_t len);
mflash_err_t mflash_erase_write(mflash_t *flash, size_t part,
                                uint32_t offset, const void *buf,
                                uint32_t len);

mflash_err_t mflash_get_stats(const mflash_t *flash, size_t part,
                              mflash_stats_t *stats);
mflash_err_t mflash_reset_stats(mflash_t *flash, size_t part);

uint32_t mflash_crc32(const void *data, uint32_t len);
mflash_err_t mflash_crc32_region(const mflash_t *flash, size_t part,
                                 uint32_t offset, uint32_t len,
                                 uint32_t *crc_out);

#ifdef __cplusplus
}
#endif

#endif /* MICROFLASH_MFLASH_H_INCLUDED */
