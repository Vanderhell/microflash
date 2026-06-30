#include "mflash.h"

static int bad_read(uint32_t addr, void *buf, void *ctx)
{
    (void)addr;
    (void)buf;
    (void)ctx;
    return 0;
}

int main(void)
{
    mflash_driver_t driver = {
        .read = bad_read,
        .write = bad_read,
        .erase = NULL,
        .ctx = NULL
    };

    return (driver.read == NULL) ? 1 : 0;
}
