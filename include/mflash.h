/*
 * microflash — Unified flash abstraction layer for embedded systems.
 *
 * Common storage interface for NOR flash, EEPROM, FRAM, and RTC backup RAM.
 * Provides: partitions, read/write/erase, CRC, erase-before-write semantics,
 * and wear tracking. Designed to be the shared HAL for nvlog, microconf,
 * microboot, and iotspool.
 *
 * C99 · Zero dependencies · Zero allocations · Portable
 *
 * SPDX-License-Identifier: MIT
 * https://github.com/Vanderhell/microflash
 */

#ifndef MFLASH_H
#define MFLASH_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/* ── Configuration ─────────────────────────────────────────────────────── */

/** Maximum number of partitions. */
#ifndef MFLASH_MAX_PARTITIONS
#define MFLASH_MAX_PARTITIONS 8
#endif

/* ── Error codes ───────────────────────────────────────────────────────── */

typedef enum {
    MFLASH_OK            =  0,
    MFLASH_ERR_NULL      = -1,
    MFLASH_ERR_IO        = -2,
    MFLASH_ERR_BOUNDS    = -3,   /**< Access outside partition.           */
    MFLASH_ERR_ALIGN     = -4,   /**< Address/size not aligned.           */
    MFLASH_ERR_FULL      = -5,   /**< Partition table full.               */
    MFLASH_ERR_NOT_FOUND = -6,   /**< Partition not found.                */
    MFLASH_ERR_ERASE     = -7,   /**< Erase required before write.        */
    MFLASH_ERR_INVALID   = -8,   /**< Invalid configuration.              */
} mflash_err_t;

const char *mflash_err_str(mflash_err_t err);

/* ── Storage type ──────────────────────────────────────────────────────── */

typedef enum {
    MFLASH_TYPE_NOR     = 0,   /**< NOR flash: erase before write, sectors.*/
    MFLASH_TYPE_EEPROM  = 1,   /**< EEPROM: byte-writable, no erase.      */
    MFLASH_TYPE_FRAM    = 2,   /**< FRAM: byte-writable, no erase, fast.  */
    MFLASH_TYPE_RAM     = 3,   /**< RAM/RTC backup: byte-writable.        */
} mflash_type_t;

const char *mflash_type_str(mflash_type_t type);

/* ── Platform driver ───────────────────────────────────────────────────── */

/**
 * Low-level storage driver. Implement once per hardware.
 * Addresses are absolute (base + offset handled by microflash).
 */
typedef struct {
    /**
     * Read bytes from storage.
     * @param addr   Absolute byte address.
     * @param buf    Destination buffer.
     * @param len    Bytes to read.
     * @param ctx    Driver context.
     * @return 0 on success, negative on error.
     */
    int (*read)(uint32_t addr, void *buf, uint32_t len, void *ctx);

    /**
     * Write bytes to storage.
     * For NOR flash: region must be erased first (0xFF).
     * For EEPROM/FRAM/RAM: write directly.
     * @return 0 on success, negative on error.
     */
    int (*write)(uint32_t addr, const void *buf, uint32_t len, void *ctx);

    /**
     * Erase a sector. Only required for NOR flash.
     * May be NULL for EEPROM/FRAM/RAM.
     * @param addr  Sector-aligned start address.
     * @param len   Bytes to erase (sector-aligned).
     * @return 0 on success, negative on error.
     */
    int (*erase)(uint32_t addr, uint32_t len, void *ctx);

    void *ctx;              /**< Driver context (SPI handle, etc.).       */
} mflash_driver_t;

/* ── Partition descriptor ──────────────────────────────────────────────── */

typedef struct {
    const char     *name;        /**< Partition name (e.g., "config").     */
    uint32_t        base;        /**< Base address in storage.             */
    uint32_t        size;        /**< Partition size in bytes.             */
    uint32_t        sector_size; /**< Erase sector size (0 for byte-writable).*/
    mflash_type_t   type;        /**< Storage type.                        */
    bool            read_only;   /**< Prevent writes?                      */
} mflash_partition_t;

/* ── Partition stats ───────────────────────────────────────────────────── */

typedef struct {
    uint32_t  writes;       /**< Total write calls.                       */
    uint32_t  reads;        /**< Total read calls.                        */
    uint32_t  erases;       /**< Total erase calls.                       */
    uint32_t  bytes_written;/**< Total bytes written.                     */
    uint32_t  bytes_read;   /**< Total bytes read.                        */
} mflash_stats_t;

/* ── Flash instance ────────────────────────────────────────────────────── */

typedef struct {
    const mflash_driver_t  *driver;
    mflash_partition_t      partitions[MFLASH_MAX_PARTITIONS];
    mflash_stats_t          stats[MFLASH_MAX_PARTITIONS];
    uint8_t                 num_partitions;
} mflash_t;

/* ── Init ──────────────────────────────────────────────────────────────── */

/**
 * Initialise flash manager.
 *
 * @param flash   Instance (caller-allocated).
 * @param driver  Platform driver callbacks.
 * @return MFLASH_OK on success.
 */
mflash_err_t mflash_init(mflash_t *flash, const mflash_driver_t *driver);

/**
 * Add a partition.
 *
 * @return Partition index (0-based) or negative error.
 */
int mflash_add_partition(mflash_t *flash, const char *name,
                          uint32_t base, uint32_t size,
                          uint32_t sector_size, mflash_type_t type,
                          bool read_only);

/* ── Partition lookup ──────────────────────────────────────────────────── */

/** Find partition index by name. Returns -1 if not found. */
int mflash_find(const mflash_t *flash, const char *name);

/** Get partition descriptor by index. */
const mflash_partition_t *mflash_partition_at(const mflash_t *flash, uint8_t index);

/** Number of partitions. */
uint8_t mflash_partition_count(const mflash_t *flash);

/* ── Read / Write / Erase ──────────────────────────────────────────────── */

/**
 * Read from a partition.
 *
 * @param flash   Flash instance.
 * @param part    Partition index.
 * @param offset  Byte offset within partition.
 * @param buf     Destination buffer.
 * @param len     Bytes to read.
 */
mflash_err_t mflash_read(mflash_t *flash, uint8_t part,
                          uint32_t offset, void *buf, uint32_t len);

/**
 * Write to a partition.
 *
 * For NOR flash: the region must be erased first.
 * For EEPROM/FRAM/RAM: writes directly.
 *
 * @param flash   Flash instance.
 * @param part    Partition index.
 * @param offset  Byte offset within partition.
 * @param buf     Source buffer.
 * @param len     Bytes to write.
 */
mflash_err_t mflash_write(mflash_t *flash, uint8_t part,
                           uint32_t offset, const void *buf, uint32_t len);

/**
 * Erase sectors in a partition.
 *
 * For NOR flash: erases aligned sectors covering [offset, offset+len).
 * For EEPROM/FRAM/RAM: fills with 0xFF (or 0x00 for RAM).
 *
 * @param flash   Flash instance.
 * @param part    Partition index.
 * @param offset  Start offset (sector-aligned for NOR).
 * @param len     Bytes to erase (sector-aligned for NOR).
 */
mflash_err_t mflash_erase(mflash_t *flash, uint8_t part,
                           uint32_t offset, uint32_t len);

/**
 * Erase-then-write: convenience for NOR flash.
 * Erases the minimum sectors covering the write region, then writes.
 * For EEPROM/FRAM/RAM, equivalent to plain write.
 */
mflash_err_t mflash_erase_write(mflash_t *flash, uint8_t part,
                                 uint32_t offset, const void *buf,
                                 uint32_t len);

/* ── Stats ─────────────────────────────────────────────────────────────── */

/** Get I/O statistics for a partition. */
mflash_err_t mflash_get_stats(const mflash_t *flash, uint8_t part,
                               mflash_stats_t *stats);

/** Reset statistics for a partition. */
mflash_err_t mflash_reset_stats(mflash_t *flash, uint8_t part);

/* ── CRC utility (shared across ecosystem) ─────────────────────────────── */

/** CRC32 — same algorithm as microconf, microboot. */
uint32_t mflash_crc32(const void *data, uint32_t len);

/**
 * Compute CRC32 of data stored in a partition.
 * Reads in chunks to avoid large stack buffers.
 */
mflash_err_t mflash_crc32_region(mflash_t *flash, uint8_t part,
                                  uint32_t offset, uint32_t len,
                                  uint32_t *crc_out);

/* ── Adapter helpers (for existing libraries) ──────────────────────────── */

/**
 * Create a microconf-compatible I/O adapter.
 *
 * Returns read/write function pointers that route through microflash
 * for a specific partition. Store the returned struct and pass to
 * mconf_load/mconf_save.
 *
 * Usage:
 *   mflash_conf_io_t conf_io;
 *   mflash_make_conf_io(&flash, config_part, &conf_io);
 *   mconf_load(&schema, &cfg, (const mconf_io_t *)&conf_io);
 */
typedef struct {
    int (*read)(uint32_t offset, void *buf, uint32_t len);
    int (*write)(uint32_t offset, const void *buf, uint32_t len);
    int (*erase)(uint32_t offset, uint32_t len);
    /* Internal — do not touch */
    mflash_t *flash;
    uint8_t   part;
} mflash_conf_io_t;

mflash_err_t mflash_make_conf_io(mflash_t *flash, uint8_t part,
                                  mflash_conf_io_t *io);

#ifdef __cplusplus
}
#endif

#endif /* MFLASH_H */
