# Security Policy

## Scope

`microflash` is a small C99 library with no heap allocation and no OS dependency. Security reports should focus on:

- memory safety defects in public operations,
- integer overflow or bounds-validation defects,
- incorrect erase/write validation that can corrupt caller-managed storage,
- packaging or workflow issues that can ship incorrect artifacts.

## Reporting

Please report suspected vulnerabilities privately through GitHub security advisories or by contacting the repository owner directly before opening a public issue.

Include:

- affected commit or tag,
- target/compiler details,
- whether the defect is in RAM, byte-writable, or NOR behavior,
- a minimal reproducer if available.

## Response expectations

Reports will be triaged as time permits. This repository does not currently publish supported release lines; use the default branch history and [CHANGELOG.md](CHANGELOG.md) for fix tracking.
