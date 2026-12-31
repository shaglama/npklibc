# npklibc

[![CI](https://github.com/shaglama/npklibc/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/shaglama/npklibc/actions/workflows/ci.yml)
[![License](https://img.shields.io/badge/license-Apache--2.0-blue)](LICENSE)

**npklibc is an experimental C standard library written in [Nitpick](https://github.com/alternative-intelligence-cp/nitpick) for x86-64 Linux.** It runs [an XXH64 checksum tool](examples/xxh64.c), zlib’s minigzip and [QOI image I/O](tests/qoi_file.c) without linking the host C library.

The first four [milestones](roadmap/work.md) provide a static `libc.a`, `crt1.o` and a set of small headers. We test the same C source against glibc and musl, and keep [reproducers](research/findings.md) for things we learn about Nitpick along the way.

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

### Round-trip a pixel

Run `scripts/test.sh` to build the [QOI](https://github.com/phoboslab/qoi) demo and reference programs. The demo reads standard input and writes standard output. It accepts tightly packed RGBA bytes for encoding and returns four bytes per pixel when decoding. Each dimension is limited to 2,048. Use it with trusted test images. The upstream decoder accepts some incomplete streams.

```sh
printf '\021\042\063\377' >build/pixel.rgba
build/O2/pixels-npklibc encode 1 1 <build/pixel.rgba >build/pixel.qoi
build/O2/pixels-npklibc decode <build/pixel.qoi | cmp - build/pixel.rgba
```

### Copy a file

After `scripts/test.sh`, run the [copy example](examples/copy.c). It accepts a path or `-` for standard input or output and refuses to overwrite an existing file.

```sh
build/O2/copy-npklibc README.md - | cmp - README.md
```

The [QOI file test](tests/qoi_file.c) also builds the upstream codec with stdio enabled. It reads `input.qoi`, writes `output.qoi` and emits the decoded RGBA bytes on stdout. The tests run it in a fresh directory and check the image on disk after close.

### Check a checksum and round-trip gzip data

After `scripts/test.sh`, try the [XXH64 example](examples/xxh64.c) and upstream [minigzip](https://github.com/madler/zlib/blob/3a4e51569cbdf19726935cd308e69d395d051935/test/minigzip.c). The example uses the upstream xxHash library with a small CLI of our own. It accepts a file or stdin and returns 1 on mismatch. Use the pipe form of minigzip here because its file mode removes the input after conversion.

```sh
printf abc | build/O2/xxh64-npklibc
# 44bc2cf5ad770999
printf abc | build/O2/xxh64-npklibc -c 44bc2cf5ad770999
build/O2/minigzip-npklibc <README.md | build/O2/minigzip-npklibc -d | cmp - README.md
```

## What works

| Area | Available today |
| --- | --- |
| Startup | Static Linux entry, `argc`, `argv`, `environ`, normal and quick exit handlers, immediate exits, `assert` and `abort` |
| Memory | `memcpy`, `memmove`, `memset`, `memcmp`, `memchr` |
| Allocation | `malloc`, `calloc`, `realloc`, `free`, `aligned_alloc`, `posix_memalign`, memory mappings and protection |
| Strings | Length, comparison, character and substring search, copy, duplication, concatenation, spans and tokenization in [string.h](include/string.h) |
| Utilities | Integer conversions, division, absolute values, `rand`, `srand`, `qsort` and `bsearch` |
| Environment | `getenv`, `setenv`, `unsetenv`, `putenv`, `clearenv` |
| Characters | All 14 C locale classification and case conversion functions in [ctype.h](include/ctype.h) |
| Files | `open`, `openat`, `fcntl`, descriptor duplication, pipes, 64-bit offsets, metadata, temporary files and [Linux error numbers](include/errno.h) |
| Streams | Standard streams, buffered byte and block I/O, positioning, pushback, dynamic lines and memory streams in [stdio.h](include/stdio.h) |
| Formatted I/O | Integer, string, character, pointer and count conversions, scansets, bounded and allocated output, descriptors, streams and `va_list` forms |
| Diagnostics | C locale `strerror`, POSIX and GNU `strerror_r`, and `perror` |

Use this with small test programs. Headers are partial. See the [feature profiles and supported interfaces](roadmap/coverage.md). Floating-point and wide conversions and positional arguments are still missing. [Stage 4](roadmap/work.md#4-processes-time-and-filesystem-utilities) covers process, time and filesystem utilities. General TLS, threading, constructors, shared libraries and binary compatibility with existing system libraries are still ahead. The [startup and ABI notes](docs/abi.md) describe the safety limits. Keep these headers and objects in a private build directory.

## Test it

- `scripts/test.sh` runs the same checks as hosted CI. It also needs Clang, curl, tar, dpkg-deb and glibc development files with the static archive. It verifies downloads of musl, QOI, xxHash and zlib, then unpacks musl and zlib under `build/`.
- `scripts/suite.sh` builds and debugs the example with the six sister tools when their binaries are available in adjacent checkouts or on PATH. It also needs the test dependencies above and permission to trace child processes. It compares npkcee and GCC builds of the same tests, image filter, checksum utility and minigzip.
- `scripts/bench.sh` measures byte operations, allocation, file streams, formatting, scanning and Nitpick string construction separately. See the [first measurements](research/findings.md) and [test procedure](docs/testing.md).

## Where it fits

[npkcee](https://github.com/shaglama/npkcee) compiles C, [npkasm](https://github.com/shaglama/npkasm) assembles startup code, [npkar](https://github.com/shaglama/npkar) builds the archive and [npkld](https://github.com/shaglama/npkld) links the executable. [npkmake](https://github.com/shaglama/npkmake) drives that build and [npkdebug](https://github.com/shaglama/npkdebug) stops at `main`.

The [roadmap](roadmap/README.md) works toward hosted C17 and C23, then broader POSIX and Linux compatibility. The [program survey](research/README.md) explains the priorities. See [coverage](roadmap/coverage.md) for the gaps and the [work list](roadmap/work.md) for dependencies and acceptance tests.

[Apache License 2.0](LICENSE)
