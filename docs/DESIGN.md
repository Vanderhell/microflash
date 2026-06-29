# Design Notes

## 1. Caller-owned state

`mflash_t` stores a by-value driver copy and pointers to caller-provided partition and statistics arrays. There is no hidden singleton or adapter registry.

## 2. Partition validation

Partition registration rejects invalid storage types, duplicate names, overlapping ranges, read-only aliases, and NOR partitions whose base or size are not erase-aligned.

## 3. Address model

All public operations work in partition-relative offsets and use subtraction-based bounds checks. The library rejects requests that would overflow `uint32_t` arithmetic before driver callbacks run.

## 4. Granularity

NOR partitions use explicit erase and program granularities. Byte-writable storage uses program granularity `1`.

## 5. Failure behavior

Driver failures map to `MFLASH_ERR_IO`. NOR erase/write is not transactional. If a driver fails after partial media modification, the caller must recover at a higher layer.

## 6. Statistics

Statistics count successful public operations only and saturate at `UINT32_MAX`.

## 7. CRC

CRC32 helpers are chunked so large regions do not require large stack buffers. `mflash_crc32_region()` uses internal reads and does not inflate public read counters.
