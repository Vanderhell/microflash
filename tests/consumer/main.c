#include "mflash.h"

#include <string.h>

static int consumer_read(uint32_t addr, void *buf, uint32_t len, void *ctx)
{
    uint8_t *mem = (uint8_t *)ctx;

    if (addr > 64U || len > 64U - addr || buf == NULL || mem == NULL) {
        return -1;
    }
    memcpy(buf, mem + addr, len);
    return 0;
}

static int consumer_write(uint32_t addr, const void *buf, uint32_t len, void *ctx)
{
    uint8_t *mem = (uint8_t *)ctx;

    if (addr > 64U || len > 64U - addr || buf == NULL || mem == NULL) {
        return -1;
    }
    memcpy(mem + addr, buf, len);
    return 0;
}

int main(void)
{
    uint8_t storage[64];
    mflash_partition_t partitions[4];
    mflash_stats_t stats[4];
    mflash_driver_t driver = { consumer_read, consumer_write, NULL, storage };
    mflash_t flash;
    uint8_t value = 0x5AU;

    memset(storage, 0xFF, sizeof(storage));
    if (mflash_init(&flash, &driver, partitions, stats, 4U) != MFLASH_OK) {
        return 1;
    }
    if (mflash_add_partition(&flash, "ram", 0U, 64U, 0U, 1U, MFLASH_TYPE_RAM, false) < 0) {
        return 1;
    }
    if (mflash_write(&flash, 0U, 0U, &value, 1U) != MFLASH_OK) {
        return 1;
    }
    return storage[0] == 0x5AU ? 0 : 1;
}
