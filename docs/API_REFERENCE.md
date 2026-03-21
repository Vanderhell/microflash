# API Reference

> **Header:** `#include "mflash.h"` · **Version:** 1.0.0

## Partition lifecycle
1. `mflash_init()` — provide driver
2. `mflash_add_partition()` — define regions
3. `mflash_read/write/erase()` — operate on partitions

## Thread safety
Not thread-safe. Wrap in mutex if multiple tasks access flash.
