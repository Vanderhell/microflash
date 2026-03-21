# Changelog

## [1.0.0] — 2026-03-21

### Added
- Partition-based flash abstraction.
- Support for NOR flash, EEPROM, FRAM, and RAM storage types.
- Sector-aligned erase for NOR, 0xFF fill for byte-writable types.
- erase_write() convenience for NOR flash.
- Bounds checking, read-only partitions.
- Per-partition I/O statistics.
- CRC32 computation over flash regions (chunked).
- microconf I/O adapter.
- 33 tests.
