# Porting Guide

`mflash.h` and `mflash.c` are C99 and C11 compatible. Provide caller-owned partition storage and statistics storage when initializing an instance.

## STM32 internal flash example

The example below assumes a target environment where the flash address is memory-mapped and the HAL programming primitive accepts an aligned double word. The `uintptr_t` conversion is target-specific and is not a generic hosted-C portability guarantee.

```c
#include "stm32f4xx_hal.h"

#include <stdint.h>
#include <string.h>

static int stm32_read(uint32_t addr, void *buf, uint32_t len, void *ctx)
{
    (void)ctx;
    memcpy(buf, (const void *)(uintptr_t)addr, len);
    return 0;
}

static int stm32_write(uint32_t addr, const void *buf, uint32_t len, void *ctx)
{
    (void)ctx;
    const uint8_t *bytes = (const uint8_t *)buf;
    uint32_t remaining = len;

    if ((len % 8U) != 0U) {
        return -1;
    }
    if (HAL_FLASH_Unlock() != HAL_OK) {
        return -1;
    }
    while (remaining > 0U) {
        uint64_t word = 0U;

        memcpy(&word, bytes, sizeof(word));
        if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_DOUBLEWORD, addr, word) != HAL_OK) {
            HAL_FLASH_Lock();
            return -1;
        }
        addr += (uint32_t)sizeof(word);
        bytes += sizeof(word);
        remaining -= (uint32_t)sizeof(word);
    }
    if (HAL_FLASH_Lock() != HAL_OK) {
        return -1;
    }
    return 0;
}

static int stm32_erase(uint32_t addr, uint32_t len, void *ctx)
{
    FLASH_EraseInitTypeDef erase = {0};
    uint32_t page_error = 0U;

    (void)ctx;
    erase.TypeErase = FLASH_TYPEERASE_SECTORS;
    erase.Sector = addr;
    erase.NbSectors = len;
    if (HAL_FLASH_Unlock() != HAL_OK) {
        return -1;
    }
    if (HAL_FLASHEx_Erase(&erase, &page_error) != HAL_OK) {
        HAL_FLASH_Lock();
        return -1;
    }
    if (HAL_FLASH_Lock() != HAL_OK) {
        return -1;
    }
    return page_error == 0xFFFFFFFFU ? 0 : -1;
}
```

## Notes

- Do not read beyond the source buffer.
- Do not dereference misaligned typed pointers.
- If a target cannot guarantee atomic record updates, add redundancy or journaling above `microflash`.
