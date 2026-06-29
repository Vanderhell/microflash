#include "mflash.h"

#include <cstdint>
#include <cstring>

struct MockCtx {
    std::uint8_t *mem;
    std::size_t size;
};

static int mock_read(std::uint32_t addr, void *buf, std::uint32_t len, void *ctx)
{
    MockCtx *mock = static_cast<MockCtx *>(ctx);

    if (mock == nullptr || buf == nullptr || addr > mock->size || len > mock->size - addr) {
        return -1;
    }
    std::memcpy(buf, mock->mem + addr, len);
    return 0;
}

static int mock_write(std::uint32_t addr, const void *buf, std::uint32_t len, void *ctx)
{
    MockCtx *mock = static_cast<MockCtx *>(ctx);

    if (mock == nullptr || buf == nullptr || addr > mock->size || len > mock->size - addr) {
        return -1;
    }
    std::memcpy(mock->mem + addr, buf, len);
    return 0;
}

int main()
{
    std::uint8_t storage[64];
    mflash_partition_t partitions[4];
    mflash_stats_t stats[4];
    MockCtx ctx{ storage, sizeof(storage) };
    mflash_driver_t driver{ mock_read, mock_write, nullptr, &ctx };
    mflash_t flash;
    std::uint8_t value = 0xAAU;

    std::memset(storage, 0xFF, sizeof(storage));
    if (mflash_init(&flash, &driver, partitions, stats, 4U) != MFLASH_OK) {
        return 1;
    }
    if (mflash_add_partition(&flash, "ram", 0U, 64U, 0U, 1U, MFLASH_TYPE_RAM, false) < 0) {
        return 1;
    }
    if (mflash_write(&flash, 0U, 0U, &value, 1U) != MFLASH_OK) {
        return 1;
    }
    return storage[0] == 0xAAU ? 0 : 1;
}
