# Cookbook

## Scope

`microflash` requires C99 or newer, does not allocate from the heap, and does not depend on an OS. The examples here are short usage patterns; API details remain in [API_REFERENCE.md](API_REFERENCE.md).

## Build the test binary directly

```sh
cc -std=c99 -Wall -Wextra -Wpedantic -Werror -Iinclude src/mflash.c tests/test_all.c -o test_all
./test_all
```

## Build with CMake

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## Build with the test Makefile

```sh
cd tests
make
```

## Install and consume with `find_package`

```sh
cmake -S . -B build-install
cmake --build build-install
cmake --install build-install --prefix "$PWD/prefix"
cmake -S tests/consumer -B build-consumer -DCMAKE_PREFIX_PATH="$PWD/prefix"
cmake --build build-consumer
ctest --test-dir build-consumer --output-on-failure
```

## ARM compile-only integration check

```sh
arm-none-eabi-gcc -std=c99 -Wall -Wextra -Wpedantic -Werror -ffreestanding -mcpu=cortex-m3 -mthumb -Iinclude -c src/mflash.c -o mflash.o
arm-none-eabi-gcc -std=c99 -Wall -Wextra -Wpedantic -Werror -ffreestanding -mcpu=cortex-m3 -mthumb -Iinclude -c tests/arm_consumer.c -o arm_consumer.o
```

## Partition validation rules

- Duplicate partition names are rejected.
- Overlapping address ranges are rejected.
- Zero-length public operations succeed without driver I/O.
- `mflash_crc32(NULL, 0)` is valid and returns `0`.

## Erase behavior by memory type

- NOR `mflash_erase_write()` only accepts full erase-unit aligned updates and rejects partial writes before driver I/O.
- RAM erase fills the target range with zeroes.
- Byte-writable erase emulation performs validated writes instead of raw sector erase behavior.
