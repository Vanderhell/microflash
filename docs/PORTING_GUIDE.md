# Porting Guide

Two files: `mflash.h` + `mflash.c`. C99. Implement one driver struct.

```c
/* STM32 internal flash example */
static int stm32_read(uint32_t addr, void *buf, uint32_t len, void *ctx) {
    memcpy(buf, (void *)addr, len);
    return 0;
}
static int stm32_write(uint32_t addr, const void *buf, uint32_t len, void *ctx) {
    HAL_FLASH_Unlock();
    for (uint32_t i = 0; i < len; i += 8) {
        HAL_FLASH_Program(FLASH_TYPEPROGRAM_DOUBLEWORD, addr + i, *(uint64_t *)(buf + i));
    }
    HAL_FLASH_Lock();
    return 0;
}
static int stm32_erase(uint32_t addr, uint32_t len, void *ctx) {
    FLASH_EraseInitTypeDef e = { ... };
    uint32_t err;
    HAL_FLASHEx_Erase(&e, &err);
    return (err == 0xFFFFFFFF) ? 0 : -1;
}
```
