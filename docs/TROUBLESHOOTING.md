# Troubleshooting

## Build questions

### C99 is required

Use a C99-or-newer compiler mode. The project minimum is C99.

### No heap or OS abstraction exists

If an integration expects allocator hooks, threads, file descriptors, or sleep APIs, that integration is outside the scope of `microflash`.

### CMake consumer cannot find the package

Install the project first, then set `CMAKE_PREFIX_PATH` to the install prefix before calling `find_package(microflash CONFIG REQUIRED)`.

### Makefile flags did not propagate

The test Makefile is intended to accept caller-provided `CC`, `CPPFLAGS`, `CFLAGS`, `LDFLAGS`, and `LDLIBS`. Inject those from the command line instead of editing the file.

## Runtime contract questions

### NOR partial erase/write fails

`mflash_erase_write()` rejects partial NOR updates and alignment violations before any driver I/O.

### RAM erase did not preserve old bytes

RAM erase is defined to zero-fill the selected range.

### Partition registration fails

Check for duplicate partition names, overlapping address ranges, invalid geometry, or a read-only alias that conflicts with the writable partition model.

### Zero-length read/write/erase looks like a no-op

That is intentional. Zero-length public operations complete successfully without driver I/O.

### CRC32 with NULL buffer

`mflash_crc32(NULL, 0)` is valid and returns `0`. Any non-zero length still requires a valid buffer.

## Verification evidence

WSL verification evidence is recorded in [CHANGELOG.md](../CHANGELOG.md) and summarized in [VERIFICATION.md](VERIFICATION.md). Static-analysis closure should not be inferred beyond what those records explicitly state.
