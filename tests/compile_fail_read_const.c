#include "mflash.h"

static mflash_t flash;
static uint8_t storage[1];
static mflash_partition_t parts[1];
static mflash_stats_t stats[1];
static int noop_read(uint32_t addr, void *buf, uint32_t len, void *ctx)
{
    (void)addr;
    (void)buf;
    (void)len;
    (void)ctx;
    return 0;
}
static int noop_write(uint32_t addr, const void *buf, uint32_t len, void *ctx)
{
    (void)addr;
    (void)buf;
    (void)len;
    (void)ctx;
    return 0;
}

int main(void)
{
    mflash_driver_t driver = { noop_read, noop_write, NULL, NULL };
    const uint8_t *dest = storage;

    (void)mflash_init(&flash, &driver, parts, stats, 1U);
    return (int)mflash_read(&flash, 0U, 0U, dest, 1U);
}
