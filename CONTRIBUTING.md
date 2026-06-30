# Contributing

In scope: bug fixes, docs, tests, portability fixes, build-system improvements.
Out of scope: heap allocation, hidden global state, adapter registries, wear-leveling engines, filesystem layers.

Please keep changes small, C99-compatible, and covered by tests.

## Project constraints

- Minimum language level: C99.
- No heap allocation.
- No OS dependency.
- Preserve the documented NOR erase/write validation and RAM zero-fill erase behavior.
- Do not weaken duplicate-name, overlap, zero-length, or CRC32 null/zero contract coverage.

## Documentation touch points

- Update [README.md](README.md) for user-facing build or integration changes.
- Update [docs/VERIFICATION.md](docs/VERIFICATION.md) for verification-process changes.
- Record released or unreleased verification evidence in [CHANGELOG.md](CHANGELOG.md) instead of duplicating long audit logs across multiple files.
