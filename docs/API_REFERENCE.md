# API Reference

## Header

`#include "mflash.h"`

## Core types

- `mflash_driver_t`: caller-owned callbacks and context.
- `mflash_partition_t`: borrowed partition metadata. `name` must remain valid for the partition lifetime.
- `mflash_stats_t`: successful public operation counters, saturated at `UINT32_MAX`.
- `mflash_t`: instance with by-value driver copy, caller-provided partition storage, caller-provided stats storage, explicit capacity, and current count.

## Initialization

`mflash_init()` requires:

- a non-NULL instance,
- a non-NULL driver,
- non-NULL read and write callbacks,
- caller-provided partition storage,
- caller-provided stats storage,
- a non-zero capacity not larger than `INT_MAX`.

## Partition rules

- Duplicate names are rejected.
- Overlapping partition ranges are rejected.
- NOR partitions require aligned base addresses, non-zero erase size, and size multiples of erase size.
- Byte-writable partitions use program granularity `1` and erase size `0`.

## I/O rules

- Zero-length read/write/erase/erase_write calls return success without driver I/O.
- Read/write/erase validate partition-relative bounds before driver callbacks.
- Write validates absolute address and length alignment against the partition program granularity.
- NOR `mflash_erase_write()` only accepts full erase-unit requests and rejects partial requests before driver I/O.
- EEPROM, FRAM, and RAM `mflash_erase_write()` behave like validated writes.

## CRC and stats

- `mflash_crc32(NULL, 0)` is supported and returns `0`.
- `mflash_crc32_region()` uses internal reads and does not count as multiple public reads.
- Statistics count successful public read/write/erase operations and saturate on overflow.

## Thread safety

Instances are not thread-safe. Reentrant use is caller-managed. No internal global adapter state exists.
