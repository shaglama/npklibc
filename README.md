# npklibc

[![CI](https://github.com/shaglama/npklibc/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/shaglama/npklibc/actions/workflows/ci.yml)
[![License](https://img.shields.io/badge/license-Apache--2.0-blue)](LICENSE)

**npklibc is an experimental C standard library written in [Nitpick](https://github.com/alternative-intelligence-cp/nitpick) for x86-64 Linux.** It lets a small C program start, handle arguments, work with bytes and talk to the kernel without linking the host C library.

The first [milestone](roadmap/work.md) builds a static `libc.a`, `crt1.o` and a set of small headers. We test the same C source against glibc and musl, and keep [reproducers](research/findings.md) for things we learn about Nitpick along the way.

## Try it

Use x86-64 Linux with Bash, Git, Python 3.10+, GCC, GNU binutils, NASM and **LLVM 20.1.8** including LLD. Set `LLVM_BIN` to the directory containing `llc`, `llvm-link`, `opt` and `ld.lld`. The default is `/usr/lib/llvm-20/bin`.

```sh
git clone https://github.com/shaglama/npklibc
cd npklibc
export LLVM_BIN=/usr/lib/llvm-20/bin
scripts/build.sh
gcc -std=c17 -O2 -ffreestanding -fno-stack-protector -nostdinc -Iinclude \
    -c examples/shout.c -o build/shout.o
"$LLVM_BIN/ld.lld" -static --gc-sections -o build/shout \
    build/O2/crt1.o build/shout.o build/O2/libc.a
build/shout hello Nitpick
# HELLO NITPICK
```

The first build fetches and builds the [pinned Nitpick compiler](.github/ci/pins.env) under `.tools/`. Later builds verify and reuse it. `scripts/build.sh -O0` puts an unoptimized build in `build/O0/`. Nothing is installed system-wide.

## What works

| Area | Available today |
| --- | --- |
| Startup | Static Linux entry, `argc`, `argv`, `environ`, return from main, `_Exit`, `_exit` |
| Memory | `memcpy`, `memmove`, `memset`, `memcmp`, `memchr` |
| Strings | `strlen`, `strnlen` with POSIX.1-2008 features, `strcmp`, `strncmp`, `strchr`, `strrchr`, `strcpy`, `strncpy` |
| Characters | All 14 C locale classification and case conversion functions in [ctype.h](include/ctype.h) |
| Descriptors | `read`, `write`, `close`, single-threaded `errno` and a [subset of error constants](include/errno.h) |

Use this with small test programs. Headers are partial. There is no allocator, stdio, general TLS, threading, constructor support, shared library or binary compatibility with an existing system libc yet. The [startup and ABI notes](docs/abi.md) describe the safety limits. Keep these headers and objects in a private build directory.

## Test it

- `scripts/test.sh` runs the same checks as hosted CI. It also needs curl, dpkg-deb and glibc development files with the static archive. It downloads a checksum-pinned musl package and extracts it under `build/`.
- `scripts/suite.sh` builds and debugs the example with the six sister tools when their binaries are available in adjacent checkouts or on PATH. It also compares an npkcee build of the C tests with GCC and glibc.
- `scripts/bench.sh` measures byte operations and Nitpick string construction separately. See the [first measurements](research/findings.md) and [test procedure](docs/testing.md).

## Where it fits

[npkcee](https://github.com/shaglama/npkcee) compiles C, [npkasm](https://github.com/shaglama/npkasm) assembles startup code, [npkar](https://github.com/shaglama/npkar) builds the archive and [npkld](https://github.com/shaglama/npkld) links the executable. [npkmake](https://github.com/shaglama/npkmake) drives that build and [npkdebug](https://github.com/shaglama/npkdebug) stops at `main`.

The [roadmap](roadmap/README.md) works toward hosted C17 and C23, then broader POSIX and Linux compatibility. The [program survey](research/README.md) explains the priorities. See [coverage](roadmap/coverage.md) for the gaps and the [work list](roadmap/work.md) for dependencies and acceptance tests.

[Apache License 2.0](LICENSE)
