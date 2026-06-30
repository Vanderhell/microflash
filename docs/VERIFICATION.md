# Verification

## Scope

This page is a short verification index. It does not replace the detailed historical record in [CHANGELOG.md](../CHANGELOG.md).

## Current documented evidence

- C99 is the minimum supported language level.
- The library has no heap allocation requirement.
- The library has no OS dependency.
- Documented build paths include direct compiler use, CMake, Makefile-driven test builds, install/export, and external `find_package` consumption.
- Documented integration coverage includes ARM Cortex-M compile-only checks via `tests/arm_consumer.c`.
- Public contract coverage includes NOR full-unit erase/write validation, RAM zero-fill erase behavior, duplicate-name rejection, overlap rejection, zero-length operation success without driver I/O, and `mflash_crc32(NULL, 0)`.

## WSL audit record

The recorded WSL verification evidence for audit timestamp `20260630_082637` is kept in [CHANGELOG.md](../CHANGELOG.md) under `Unreleased -> Verification`.

That record includes:

- repository path, branch, HEAD, tag state, and `git describe` context,
- tool versions,
- strict GCC and Clang runtime passes,
- sanitizer passes,
- CMake/CTest passes,
- install/export consumer pass,
- Makefile gate passes,
- ARM compile-only core pass.

## Limits

- Do not treat ignored `.wsl_audit/` files as repository dirtiness.
- Do not treat generated audit helper sources as tracked project defects.
- Do not claim scan-build passed unless a specific record says so.
