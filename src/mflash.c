/*
 * microflash - Implementation.
 *
 * SPDX-License-Identifier: MIT
 * https://github.com/Vanderhell/microflash
 */

#include "mflash.h"

#include <limits.h>
#include <string.h>

enum {
    MFLASH_IO_CHUNK = 64U
};

static const uint32_t mflash_crc32_poly = 0xEDB88320U;
static const uint32_t mflash_crc32_init = 0xFFFFFFFFU;

static bool mflash_type_is_valid(mflash_type_t type)
{
    switch (type) {
    case MFLASH_TYPE_NOR:
    case MFLASH_TYPE_EEPROM:
    case MFLASH_TYPE_FRAM:
    case MFLASH_TYPE_RAM:
        return true;
    default:
        return false;
    }
}

static const char *mflash_type_name(mflash_type_t type)
{
    switch (type) {
    case MFLASH_TYPE_NOR:
        return "NOR";
    case MFLASH_TYPE_EEPROM:
        return "EEPROM";
    case MFLASH_TYPE_FRAM:
        return "FRAM";
    case MFLASH_TYPE_RAM:
        return "RAM";
    default:
        return "?";
    }
}

static bool mflash_u32_span_end(uint32_t base, uint32_t size, uint32_t *end_out)
{
    if (size == 0U) {
        return false;
    }
    if (base > UINT32_MAX - (size - 1U)) {
        return false;
    }
    *end_out = base + size - 1U;
    return true;
}

static bool mflash_u32_span_fits(uint32_t size, uint32_t offset, uint32_t len)
{
    return (offset <= size) && (len <= (size - offset));
}

static bool mflash_u32_add(uint32_t lhs, uint32_t rhs, uint32_t *sum_out)
{
    if (rhs > UINT32_MAX - lhs) {
        return false;
    }
    *sum_out = lhs + rhs;
    return true;
}

static bool mflash_name_matches(const char *lhs, const char *rhs)
{
    return lhs != NULL && rhs != NULL && strcmp(lhs, rhs) == 0;
}

static bool mflash_partitions_overlap(const mflash_partition_t *lhs,
                                      const mflash_partition_t *rhs)
{
    uint32_t lhs_end = 0U;
    uint32_t rhs_end = 0U;

    if (!mflash_u32_span_end(lhs->base, lhs->size, &lhs_end)) {
        return true;
    }
    if (!mflash_u32_span_end(rhs->base, rhs->size, &rhs_end)) {
        return true;
    }

    return (lhs->base <= rhs_end) && (rhs->base <= lhs_end);
}

static bool mflash_partition_contract_valid(const mflash_partition_t *part)
{
    uint32_t ignored_end = 0U;

    if (part == NULL || part->name == NULL || !mflash_type_is_valid(part->type)) {
        return false;
    }
    if (part->size == 0U) {
        return false;
    }
    if (!mflash_u32_span_end(part->base, part->size, &ignored_end)) {
        return false;
    }

    switch (part->type) {
    case MFLASH_TYPE_NOR:
        if (part->erase_size == 0U || part->program_size == 0U) {
            return false;
        }
        if ((part->base % part->erase_size) != 0U) {
            return false;
        }
        if ((part->size % part->erase_size) != 0U) {
            return false;
        }
        if ((part->erase_size % part->program_size) != 0U) {
            return false;
        }
        return true;
    case MFLASH_TYPE_EEPROM:
    case MFLASH_TYPE_FRAM:
    case MFLASH_TYPE_RAM:
        return part->erase_size == 0U && part->program_size == 1U;
    default:
        return false;
    }
}

static void mflash_stats_reset_one(mflash_stats_t *stats)
{
    if (stats != NULL) {
        memset(stats, 0, sizeof(*stats));
    }
}

static void mflash_stat_inc(uint32_t *value)
{
    if (*value < UINT32_MAX) {
        (*value)++;
    }
}

static void mflash_stat_add(uint32_t *value, uint32_t amount)
{
    if (amount > UINT32_MAX - *value) {
        *value = UINT32_MAX;
    } else {
        *value += amount;
    }
}

static const mflash_partition_t *mflash_partition_const(const mflash_t *flash,
                                                        size_t part)
{
    return &flash->partitions[part];
}

static mflash_err_t mflash_driver_read(const mflash_t *flash, size_t part,
                                       uint32_t offset, void *buf,
                                       uint32_t len, bool count_stats)
{
    const mflash_partition_t *partition = mflash_partition_const(flash, part);
    uint32_t abs_addr = 0U;
    int rc = 0;

    if (!mflash_u32_span_fits(partition->size, offset, len)) {
        return MFLASH_ERR_BOUNDS;
    }
    if (!mflash_u32_add(partition->base, offset, &abs_addr)) {
        return MFLASH_ERR_BOUNDS;
    }

    rc = flash->driver.read(abs_addr, buf, len, flash->driver.ctx);
    if (rc != 0) {
        return MFLASH_ERR_IO;
    }

    if (count_stats) {
        mflash_stats_t *stats = &flash->stats[part];
        mflash_stat_inc(&stats->reads);
        mflash_stat_add(&stats->bytes_read, len);
    }

    return MFLASH_OK;
}

static mflash_err_t mflash_driver_write(const mflash_t *flash, size_t part,
                                        uint32_t offset, const void *buf,
                                        uint32_t len, bool count_stats)
{
    const mflash_partition_t *partition = mflash_partition_const(flash, part);
    uint32_t abs_addr = 0U;
    int rc = 0;

    if (partition->read_only) {
        return MFLASH_ERR_INVALID;
    }
    if (!mflash_type_is_valid(partition->type)) {
        return MFLASH_ERR_INVALID;
    }
    if (partition->program_size == 0U) {
        return MFLASH_ERR_INVALID;
    }
    if (!mflash_u32_span_fits(partition->size, offset, len)) {
        return MFLASH_ERR_BOUNDS;
    }
    if (!mflash_u32_add(partition->base, offset, &abs_addr)) {
        return MFLASH_ERR_BOUNDS;
    }
    if ((abs_addr % partition->program_size) != 0U) {
        return MFLASH_ERR_ALIGN;
    }
    if ((len % partition->program_size) != 0U) {
        return MFLASH_ERR_ALIGN;
    }

    rc = flash->driver.write(abs_addr, buf, len, flash->driver.ctx);
    if (rc != 0) {
        return MFLASH_ERR_IO;
    }

    if (count_stats) {
        mflash_stats_t *stats = &flash->stats[part];
        mflash_stat_inc(&stats->writes);
        mflash_stat_add(&stats->bytes_written, len);
    }

    return MFLASH_OK;
}

static mflash_err_t mflash_fill_with_byte(const mflash_t *flash, size_t part,
                                          uint32_t offset, uint32_t len,
                                          uint8_t value)
{
    uint8_t chunk[MFLASH_IO_CHUNK];
    uint32_t remaining = len;
    uint32_t cursor = offset;

    memset(chunk, value, sizeof(chunk));
    while (remaining > 0U) {
        uint32_t n = remaining < (uint32_t)sizeof(chunk) ? remaining : (uint32_t)sizeof(chunk);
        mflash_err_t err = mflash_driver_write(flash, part, cursor, chunk, n, false);
        if (err != MFLASH_OK) {
            return err;
        }
        cursor += n;
        remaining -= n;
    }

    return MFLASH_OK;
}

const char *mflash_err_str(mflash_err_t err)
{
    switch (err) {
    case MFLASH_OK:
        return "ok";
    case MFLASH_ERR_NULL:
        return "null pointer";
    case MFLASH_ERR_IO:
        return "io error";
    case MFLASH_ERR_BOUNDS:
        return "out of bounds";
    case MFLASH_ERR_ALIGN:
        return "alignment error";
    case MFLASH_ERR_FULL:
        return "partition table full";
    case MFLASH_ERR_NOT_FOUND:
        return "not found";
    case MFLASH_ERR_INVALID:
        return "invalid config";
    default:
        return "unknown error";
    }
}

const char *mflash_type_str(mflash_type_t type)
{
    return mflash_type_name(type);
}

mflash_err_t mflash_init(mflash_t *flash, const mflash_driver_t *driver,
                         mflash_partition_t *partitions,
                         mflash_stats_t *stats, size_t capacity)
{
    if (flash == NULL || driver == NULL || partitions == NULL || stats == NULL) {
        return MFLASH_ERR_NULL;
    }
    if (driver->read == NULL || driver->write == NULL) {
        return MFLASH_ERR_NULL;
    }
    if (capacity == 0U || capacity > (size_t)INT_MAX) {
        return MFLASH_ERR_INVALID;
    }

    flash->driver = *driver;
    flash->partitions = partitions;
    flash->stats = stats;
    flash->capacity = capacity;
    flash->count = 0U;
    memset(flash->partitions, 0, capacity * sizeof(*flash->partitions));
    memset(flash->stats, 0, capacity * sizeof(*flash->stats));

    return MFLASH_OK;
}

int mflash_add_partition(mflash_t *flash, const char *name,
                         uint32_t base, uint32_t size,
                         uint32_t erase_size, uint32_t program_size,
                         mflash_type_t type, bool read_only)
{
    mflash_partition_t candidate;
    size_t i = 0U;

    if (flash == NULL || name == NULL) {
        return MFLASH_ERR_NULL;
    }
    if (flash->partitions == NULL || flash->stats == NULL) {
        return MFLASH_ERR_INVALID;
    }
    if (flash->count >= flash->capacity) {
        return MFLASH_ERR_FULL;
    }
    if (!mflash_type_is_valid(type)) {
        return MFLASH_ERR_INVALID;
    }

    candidate.name = name;
    candidate.base = base;
    candidate.size = size;
    candidate.erase_size = erase_size;
    candidate.program_size = program_size;
    candidate.type = type;
    candidate.read_only = read_only;

    if (!mflash_partition_contract_valid(&candidate)) {
        return MFLASH_ERR_INVALID;
    }

    for (i = 0U; i < flash->count; i++) {
        const mflash_partition_t *existing = mflash_partition_const(flash, i);

        if (mflash_name_matches(existing->name, name)) {
            return MFLASH_ERR_INVALID;
        }
        if (mflash_partitions_overlap(existing, &candidate)) {
            return MFLASH_ERR_INVALID;
        }
    }

    flash->partitions[flash->count] = candidate;
    mflash_stats_reset_one(&flash->stats[flash->count]);
    flash->count++;

    return (int)(flash->count - 1U);
}

int mflash_find(const mflash_t *flash, const char *name)
{
    size_t i = 0U;

    if (flash == NULL || name == NULL || flash->partitions == NULL) {
        return -1;
    }
    for (i = 0U; i < flash->count; i++) {
        if (mflash_name_matches(flash->partitions[i].name, name)) {
            if (i > (size_t)INT_MAX) {
                return -1;
            }
            return (int)i;
        }
    }
    return -1;
}

const mflash_partition_t *mflash_partition_at(const mflash_t *flash,
                                              size_t index)
{
    if (flash == NULL || flash->partitions == NULL || index >= flash->count) {
        return NULL;
    }
    return &flash->partitions[index];
}

size_t mflash_partition_count(const mflash_t *flash)
{
    if (flash == NULL) {
        return 0U;
    }
    return flash->count;
}

mflash_err_t mflash_read(const mflash_t *flash, size_t part,
                         uint32_t offset, void *buf, uint32_t len)
{
    mflash_err_t err = MFLASH_OK;

    if (flash == NULL || buf == NULL) {
        return (len == 0U && flash != NULL) ? MFLASH_OK : MFLASH_ERR_NULL;
    }
    if (part >= flash->count) {
        return MFLASH_ERR_NOT_FOUND;
    }
    if (len == 0U) {
        return MFLASH_OK;
    }

    err = mflash_driver_read(flash, part, offset, buf, len, true);
    return err;
}

mflash_err_t mflash_write(const mflash_t *flash, size_t part,
                          uint32_t offset, const void *buf, uint32_t len)
{
    if (flash == NULL || buf == NULL) {
        return (len == 0U && flash != NULL) ? MFLASH_OK : MFLASH_ERR_NULL;
    }
    if (part >= flash->count) {
        return MFLASH_ERR_NOT_FOUND;
    }
    if (len == 0U) {
        return MFLASH_OK;
    }

    return mflash_driver_write(flash, part, offset, buf, len, true);
}

mflash_err_t mflash_erase(mflash_t *flash, size_t part,
                          uint32_t offset, uint32_t len)
{
    const mflash_partition_t *partition = NULL;
    uint32_t abs_addr = 0U;
    int rc = 0;

    if (flash == NULL) {
        return MFLASH_ERR_NULL;
    }
    if (part >= flash->count) {
        return MFLASH_ERR_NOT_FOUND;
    }
    partition = mflash_partition_const(flash, part);
    if (!mflash_type_is_valid(partition->type)) {
        return MFLASH_ERR_INVALID;
    }
    if (partition->read_only) {
        return MFLASH_ERR_INVALID;
    }
    if (len == 0U) {
        return MFLASH_OK;
    }
    if (!mflash_u32_span_fits(partition->size, offset, len)) {
        return MFLASH_ERR_BOUNDS;
    }
    if (partition->type == MFLASH_TYPE_NOR) {
        if ((partition->erase_size == 0U) ||
            ((offset % partition->erase_size) != 0U) ||
            ((len % partition->erase_size) != 0U)) {
            return MFLASH_ERR_ALIGN;
        }
        if (flash->driver.erase == NULL) {
            return MFLASH_ERR_IO;
        }
        if (!mflash_u32_add(partition->base, offset, &abs_addr)) {
            return MFLASH_ERR_BOUNDS;
        }
        rc = flash->driver.erase(abs_addr, len, flash->driver.ctx);
        if (rc != 0) {
            return MFLASH_ERR_IO;
        }
    } else {
        uint8_t value = (partition->type == MFLASH_TYPE_RAM) ? 0x00U : 0xFFU;

        rc = (int)mflash_fill_with_byte(flash, part, offset, len, value);
        if (rc != MFLASH_OK) {
            return (mflash_err_t)rc;
        }
    }

    mflash_stat_inc(&flash->stats[part].erases);
    return MFLASH_OK;
}

mflash_err_t mflash_erase_write(mflash_t *flash, size_t part,
                                uint32_t offset, const void *buf,
                                uint32_t len)
{
    const mflash_partition_t *partition = NULL;
    uint32_t abs_addr = 0U;

    if (flash == NULL || buf == NULL) {
        return (len == 0U && flash != NULL) ? MFLASH_OK : MFLASH_ERR_NULL;
    }
    if (part >= flash->count) {
        return MFLASH_ERR_NOT_FOUND;
    }
    partition = mflash_partition_const(flash, part);
    if (!mflash_type_is_valid(partition->type)) {
        return MFLASH_ERR_INVALID;
    }
    if (len == 0U) {
        return MFLASH_OK;
    }

    if (partition->type == MFLASH_TYPE_NOR) {
        if (partition->erase_size == 0U) {
            return MFLASH_ERR_INVALID;
        }
        if ((offset % partition->erase_size) != 0U ||
            (len % partition->erase_size) != 0U) {
            return MFLASH_ERR_ALIGN;
        }
        if (!mflash_u32_span_fits(partition->size, offset, len)) {
            return MFLASH_ERR_BOUNDS;
        }
        if ((partition->base % partition->erase_size) != 0U) {
            return MFLASH_ERR_INVALID;
        }
        if (partition->program_size == 0U) {
            return MFLASH_ERR_INVALID;
        }
        if ((partition->erase_size % partition->program_size) != 0U) {
            return MFLASH_ERR_INVALID;
        }
        if (!mflash_u32_add(partition->base, offset, &abs_addr)) {
            return MFLASH_ERR_BOUNDS;
        }
        if (((abs_addr % partition->program_size) != 0U) ||
            ((len % partition->program_size) != 0U)) {
            return MFLASH_ERR_ALIGN;
        }

        if (mflash_erase(flash, part, offset, len) != MFLASH_OK) {
            return MFLASH_ERR_IO;
        }
        return mflash_write(flash, part, offset, buf, len);
    }

    return mflash_write(flash, part, offset, buf, len);
}

mflash_err_t mflash_get_stats(const mflash_t *flash, size_t part,
                              mflash_stats_t *stats)
{
    if (flash == NULL || stats == NULL) {
        return MFLASH_ERR_NULL;
    }
    if (part >= flash->count) {
        return MFLASH_ERR_NOT_FOUND;
    }

    *stats = flash->stats[part];
    return MFLASH_OK;
}

mflash_err_t mflash_reset_stats(mflash_t *flash, size_t part)
{
    if (flash == NULL) {
        return MFLASH_ERR_NULL;
    }
    if (part >= flash->count) {
        return MFLASH_ERR_NOT_FOUND;
    }

    mflash_stats_reset_one(&flash->stats[part]);
    return MFLASH_OK;
}

uint32_t mflash_crc32(const void *data, uint32_t len)
{
    const uint8_t *bytes = (const uint8_t *)data;
    uint32_t crc = mflash_crc32_init;
    uint32_t i = 0U;

    if (len == 0U) {
        return 0U;
    }
    if (bytes == NULL) {
        return 0U;
    }

    for (i = 0U; i < len; i++) {
        uint32_t bit = 0U;

        crc ^= bytes[i];
        for (bit = 0U; bit < 8U; bit++) {
            if ((crc & 1U) != 0U) {
                crc = (crc >> 1) ^ mflash_crc32_poly;
            } else {
                crc >>= 1;
            }
        }
    }

    return crc ^ mflash_crc32_init;
}

mflash_err_t mflash_crc32_region(const mflash_t *flash, size_t part,
                                 uint32_t offset, uint32_t len,
                                 uint32_t *crc_out)
{
    uint8_t chunk[MFLASH_IO_CHUNK];
    uint32_t remaining = 0U;
    uint32_t cursor = 0U;
    uint32_t crc = mflash_crc32_init;

    if (flash == NULL || crc_out == NULL) {
        return MFLASH_ERR_NULL;
    }
    if (part >= flash->count) {
        return MFLASH_ERR_NOT_FOUND;
    }
    if (len == 0U) {
        *crc_out = 0U;
        return MFLASH_OK;
    }
    if (!mflash_u32_span_fits(flash->partitions[part].size, offset, len)) {
        return MFLASH_ERR_BOUNDS;
    }

    remaining = len;
    cursor = offset;

    while (remaining > 0U) {
        uint32_t n = remaining < (uint32_t)sizeof(chunk) ? remaining : (uint32_t)sizeof(chunk);
        mflash_err_t err = mflash_driver_read(flash, part, cursor, chunk, n, false);
        uint32_t i = 0U;

        if (err != MFLASH_OK) {
            return err;
        }
        for (i = 0U; i < n; i++) {
            uint32_t bit = 0U;

            crc ^= chunk[i];
            for (bit = 0U; bit < 8U; bit++) {
                if ((crc & 1U) != 0U) {
                    crc = (crc >> 1) ^ mflash_crc32_poly;
                } else {
                    crc >>= 1;
                }
            }
        }
        cursor += n;
        remaining -= n;
    }

    *crc_out = crc ^ mflash_crc32_init;
    return MFLASH_OK;
}
