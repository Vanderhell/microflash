# Changelog

## Unreleased

### Changed
- Removed the unsafe microconf adapter API and its compatibility claims.
- Switched `mflash_t` to caller-provided partition and statistics storage with explicit capacity.
- Replaced fixed-size partition state with explicit caller-owned arrays and `size_t` counts.
- Made NOR erase/write alignment explicit and reject partial updates before driver I/O.
- Normalized RAM erase to zero-fill and byte-writable erase emulation to validated writes.
- Documented statistics saturation and CRC32 null/zero-length behavior.

### Added
- Additional compile-fail, multi-translation-unit, and consumer-compatibility coverage.

## Historical snapshot

The repository bootstrap commit is retained in Git history, but no released version tag is published.
