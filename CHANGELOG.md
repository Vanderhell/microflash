# Changelog

## Unreleased

### Verification
- WSL audit evidence recorded on `20260630_082637` from `/mnt/c/Users/vande/Desktop/github/audited/microflash/microflash` on `master` at `60541ed04cc9a6e3746ce3e1dc305c81ff3cff1e`; `git tag --list` was empty and `git describe --tags --always --dirty` returned `60541ed-dirty` because ignored local files were present.
- Tool versions observed in the audit: GCC 13.3.0, Clang 18.1.3, CMake 3.28.3, CTest 3.28.3, GNU Make 4.3, Ninja 1.11.1, cppcheck 2.13.0, clang-tidy 18.1.3, arm-none-eabi-gcc 13.2.1.
- Passed gates documented from the audit: direct GCC C99/C11 strict runtime 48/48; GCC ASan/UBSan/ASan+UBSan 48/48; direct Clang C99/C11 strict runtime 48/48; Clang ASan/UBSan/ASan+UBSan 48/48; CMake GCC configure/build/CTest 7/7; CMake Clang configure/build/CTest 7/7; install/export external `find_package(microflash CONFIG REQUIRED)` consumer 1/1; plain make dry-run flag injection; plain make runtime with injected flags 48/48; ARM Cortex-M compile-only core.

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
