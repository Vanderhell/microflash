/*
 * microflash — Implementation.
 *
 * SPDX-License-Identifier: MIT
 * https://github.com/Vanderhell/microflash
 */

#include "mflash.h"
#include <string.h>

/* ── Strings ───────────────────────────────────────────────────────────── */

const char *mflash_err_str(mflash_err_t err)
{
    switch (err) {
    case MFLASH_OK:            return "ok";
    case MFLASH_ERR_NULL:      return "null pointer";
    case MFLASH_ERR_IO:        return "io error";
    case MFLASH_ERR_BOUNDS:    return "out of bounds";
    case MFLASH_ERR_ALIGN:     return "alignment error";
    case MFLASH_ERR_FULL:      return "partition table full";
    case MFLASH_ERR_NOT_FOUND: return "not found";
    case MFLASH_ERR_ERASE:     return "erase required";
    case MFLASH_ERR_INVALID:   return "invalid config";
    default:                   return "unknown error";
    }
}

const char *mflash_type_str(mflash_type_t type)
{
    switch (type) {
    case MFLASH_TYPE_NOR:    return "NOR";
    case MFLASH_TYPE_EEPROM: return "EEPROM";
    case MFLASH_TYPE_FRAM:   return "FRAM";
    case MFLASH_TYPE_RAM:    return "RAM";
    default:                 return "?";
    }
}

/* ── CRC32 (shared — same as microconf/microboot) ─────────────────────── */

uint32_t mflash_crc32(const void *data, uint32_t len)
{
    const uint8_t *p = (const uint8_t *)data;
    uint32_t crc = 0xFFFFFFFFU;

    for (uint32_t i = 0; i < len; i++) {
        crc ^= p[i];
        for (int bit = 0; bit < 8; bit++) {
            if (crc & 1U)
                crc = (crc >> 1) ^ 0xEDB88320U;
            else
                crc >>= 1;
        }
    }
    return crc ^ 0xFFFFFFFFU;
}

/* ── Helpers ───────────────────────────────────────────────────────────── */

static bool bounds_check(const mflash_partition_t *p, uint32_t offset,
                          uint32_t len)
{
    if (offset + len > p->size) return false;
    if (offset + len < offset) return false;  /* overflow */
    return true;
}

static bool is_sector_aligned(const mflash_partition_t *p, uint32_t offset,
                               uint32_t len)
{
    if (p->sector_size == 0) return true;  /* byte-addressable */
    return (offset % p->sector_size == 0) && (len % p->sector_size == 0);
}

/* ── Init ──────────────────────────────────────────────────────────────── */

mflash_err_t mflash_init(mflash_t *flash, const mflash_driver_t *driver)
{
    if (flash == NULL || driver == NULL) return MFLASH_ERR_NULL;
    if (driver->read == NULL || driver->write == NULL) return MFLASH_ERR_NULL;

    memset(flash, 0, sizeof(*flash));
    flash->driver = driver;

    return MFLASH_OK;
}

int mflash_add_partition(mflash_t *flash, const char *name,
                          uint32_t base, uint32_t size,
                          uint32_t sector_size, mflash_type_t type,
                          bool read_only)
{
    if (flash == NULL || name == NULL) return MFLASH_ERR_NULL;
    if (flash->num_partitions >= MFLASH_MAX_PARTITIONS) return MFLASH_ERR_FULL;
    if (size == 0) return MFLASH_ERR_INVALID;

    /* NOR flash must have sector_size > 0 */
    if (type == MFLASH_TYPE_NOR && sector_size == 0) return MFLASH_ERR_INVALID;

    uint8_t idx = flash->num_partitions;
    mflash_partition_t *p = &flash->partitions[idx];

    p->name        = name;
    p->base        = base;
    p->size        = size;
    p->sector_size = sector_size;
    p->type        = type;
    p->read_only   = read_only;

    memset(&flash->stats[idx], 0, sizeof(mflash_stats_t));
    flash->num_partitions++;

    return (int)idx;
}

/* ── Partition lookup ──────────────────────────────────────────────────── */

int mflash_find(const mflash_t *flash, const char *name)
{
    if (flash == NULL || name == NULL) return -1;

    for (uint8_t i = 0; i < flash->num_partitions; i++) {
        if (flash->partitions[i].name != NULL &&
            strcmp(flash->partitions[i].name, name) == 0) {
            return (int)i;
        }
    }
    return -1;
}

const mflash_partition_t *mflash_partition_at(const mflash_t *flash,
                                               uint8_t index)
{
    if (flash == NULL || index >= flash->num_partitions) return NULL;
    return &flash->partitions[index];
}

uint8_t mflash_partition_count(const mflash_t *flash)
{
    if (flash == NULL) return 0;
    return flash->num_partitions;
}

/* ── Read ──────────────────────────────────────────────────────────────── */

mflash_err_t mflash_read(mflash_t *flash, uint8_t part,
                          uint32_t offset, void *buf, uint32_t len)
{
    if (flash == NULL || buf == NULL) return MFLASH_ERR_NULL;
    if (part >= flash->num_partitions) return MFLASH_ERR_NOT_FOUND;
    if (len == 0) return MFLASH_OK;

    const mflash_partition_t *p = &flash->partitions[part];
    if (!bounds_check(p, offset, len)) return MFLASH_ERR_BOUNDS;

    uint32_t abs_addr = p->base + offset;
    int rc = flash->driver->read(abs_addr, buf, len, flash->driver->ctx);
    if (rc != 0) return MFLASH_ERR_IO;

    flash->stats[part].reads++;
    flash->stats[part].bytes_read += len;

    return MFLASH_OK;
}

/* ── Write ─────────────────────────────────────────────────────────────── */

mflash_err_t mflash_write(mflash_t *flash, uint8_t part,
                           uint32_t offset, const void *buf, uint32_t len)
{
    if (flash == NULL || buf == NULL) return MFLASH_ERR_NULL;
    if (part >= flash->num_partitions) return MFLASH_ERR_NOT_FOUND;
    if (len == 0) return MFLASH_OK;

    const mflash_partition_t *p = &flash->partitions[part];
    if (p->read_only) return MFLASH_ERR_INVALID;
    if (!bounds_check(p, offset, len)) return MFLASH_ERR_BOUNDS;

    uint32_t abs_addr = p->base + offset;
    int rc = flash->driver->write(abs_addr, buf, len, flash->driver->ctx);
    if (rc != 0) return MFLASH_ERR_IO;

    flash->stats[part].writes++;
    flash->stats[part].bytes_written += len;

    return MFLASH_OK;
}

/* ── Erase ─────────────────────────────────────────────────────────────── */

mflash_err_t mflash_erase(mflash_t *flash, uint8_t part,
                           uint32_t offset, uint32_t len)
{
    if (flash == NULL) return MFLASH_ERR_NULL;
    if (part >= flash->num_partitions) return MFLASH_ERR_NOT_FOUND;
    if (len == 0) return MFLASH_OK;

    const mflash_partition_t *p = &flash->partitions[part];
    if (p->read_only) return MFLASH_ERR_INVALID;
    if (!bounds_check(p, offset, len)) return MFLASH_ERR_BOUNDS;

    if (p->type == MFLASH_TYPE_NOR) {
        /* NOR: must be sector-aligned, use driver erase */
        if (!is_sector_aligned(p, offset, len)) return MFLASH_ERR_ALIGN;
        if (flash->driver->erase == NULL) return MFLASH_ERR_IO;

        uint32_t abs_addr = p->base + offset;
        int rc = flash->driver->erase(abs_addr, len, flash->driver->ctx);
        if (rc != 0) return MFLASH_ERR_IO;
    } else {
        /* EEPROM/FRAM/RAM: fill with 0xFF via write */
        uint8_t ff_buf[64];
        memset(ff_buf, 0xFF, sizeof(ff_buf));

        uint32_t remaining = len;
        uint32_t pos = offset;
        while (remaining > 0) {
            uint32_t chunk = remaining < sizeof(ff_buf) ? remaining : sizeof(ff_buf);
            uint32_t abs_addr = p->base + pos;
            int rc = flash->driver->write(abs_addr, ff_buf, chunk, flash->driver->ctx);
            if (rc != 0) return MFLASH_ERR_IO;
            pos += chunk;
            remaining -= chunk;
        }
    }

    flash->stats[part].erases++;
    return MFLASH_OK;
}

/* ── Erase + Write ─────────────────────────────────────────────────────── */

mflash_err_t mflash_erase_write(mflash_t *flash, uint8_t part,
                                 uint32_t offset, const void *buf,
                                 uint32_t len)
{
    if (flash == NULL || buf == NULL) return MFLASH_ERR_NULL;
    if (part >= flash->num_partitions) return MFLASH_ERR_NOT_FOUND;

    const mflash_partition_t *p = &flash->partitions[part];

    if (p->type == MFLASH_TYPE_NOR && p->sector_size > 0) {
        /* Calculate sector-aligned erase region */
        uint32_t erase_start = (offset / p->sector_size) * p->sector_size;
        uint32_t erase_end = offset + len;
        /* Round up to sector boundary */
        erase_end = ((erase_end + p->sector_size - 1) / p->sector_size) * p->sector_size;
        uint32_t erase_len = erase_end - erase_start;

        mflash_err_t err = mflash_erase(flash, part, erase_start, erase_len);
        if (err != MFLASH_OK) return err;
    }

    return mflash_write(flash, part, offset, buf, len);
}

/* ── Stats ─────────────────────────────────────────────────────────────── */

mflash_err_t mflash_get_stats(const mflash_t *flash, uint8_t part,
                               mflash_stats_t *stats)
{
    if (flash == NULL || stats == NULL) return MFLASH_ERR_NULL;
    if (part >= flash->num_partitions) return MFLASH_ERR_NOT_FOUND;

    *stats = flash->stats[part];
    return MFLASH_OK;
}

mflash_err_t mflash_reset_stats(mflash_t *flash, uint8_t part)
{
    if (flash == NULL) return MFLASH_ERR_NULL;
    if (part >= flash->num_partitions) return MFLASH_ERR_NOT_FOUND;

    memset(&flash->stats[part], 0, sizeof(mflash_stats_t));
    return MFLASH_OK;
}

/* ── CRC32 over region ─────────────────────────────────────────────────── */

mflash_err_t mflash_crc32_region(mflash_t *flash, uint8_t part,
                                  uint32_t offset, uint32_t len,
                                  uint32_t *crc_out)
{
    if (flash == NULL || crc_out == NULL) return MFLASH_ERR_NULL;
    if (part >= flash->num_partitions) return MFLASH_ERR_NOT_FOUND;
    if (!bounds_check(&flash->partitions[part], offset, len)) return MFLASH_ERR_BOUNDS;

    uint32_t crc = 0xFFFFFFFFU;
    uint8_t chunk[64];
    uint32_t remaining = len;
    uint32_t pos = offset;

    while (remaining > 0) {
        uint32_t n = remaining < sizeof(chunk) ? remaining : sizeof(chunk);
        mflash_err_t err = mflash_read(flash, part, pos, chunk, n);
        if (err != MFLASH_OK) return err;

        /* Incremental CRC */
        for (uint32_t i = 0; i < n; i++) {
            crc ^= chunk[i];
            for (int bit = 0; bit < 8; bit++) {
                if (crc & 1U)
                    crc = (crc >> 1) ^ 0xEDB88320U;
                else
                    crc >>= 1;
            }
        }

        pos += n;
        remaining -= n;
    }

    *crc_out = crc ^ 0xFFFFFFFFU;
    return MFLASH_OK;
}

/* ── Adapter for microconf ─────────────────────────────────────────────── */

static mflash_conf_io_t *g_active_io = NULL;

static int conf_io_read(uint32_t offset, void *buf, uint32_t len)
{
    if (g_active_io == NULL) return -1;
    return (mflash_read(g_active_io->flash, g_active_io->part,
                         offset, buf, len) == MFLASH_OK) ? 0 : -1;
}

static int conf_io_write(uint32_t offset, const void *buf, uint32_t len)
{
    if (g_active_io == NULL) return -1;
    return (mflash_erase_write(g_active_io->flash, g_active_io->part,
                                offset, buf, len) == MFLASH_OK) ? 0 : -1;
}

static int conf_io_erase(uint32_t offset, uint32_t len)
{
    if (g_active_io == NULL) return -1;
    return (mflash_erase(g_active_io->flash, g_active_io->part,
                          offset, len) == MFLASH_OK) ? 0 : -1;
}

mflash_err_t mflash_make_conf_io(mflash_t *flash, uint8_t part,
                                  mflash_conf_io_t *io)
{
    if (flash == NULL || io == NULL) return MFLASH_ERR_NULL;
    if (part >= flash->num_partitions) return MFLASH_ERR_NOT_FOUND;

    io->flash = flash;
    io->part  = part;
    io->read  = conf_io_read;
    io->write = conf_io_write;
    io->erase = conf_io_erase;
    g_active_io = io;

    return MFLASH_OK;
}
