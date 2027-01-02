# npklibc

[![CI](https://github.com/shaglama/npklibc/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/shaglama/npklibc/actions/workflows/ci.yml)
[![License](https://img.shields.io/badge/license-Apache--2.0-blue)](LICENSE)

**npklibc is an experimental C standard library written in [Nitpick](https://github.com/alternative-intelligence-cp/nitpick) for x86-64 Linux.** It runs the [SQLite 3.50.4 engine and shell](#run-a-sqlite-transaction), Lua 5.4.7, [dash 0.5.12](#inspect-a-directory-and-run-a-posix-shell), the chibicc C compiler, [an XXH64 checksum tool](examples/xxh64.c), zlib’s minigzip and [QOI image I/O](tests/qoi_file.c) without linking the host C library.

The [build](roadmap/work.md) produces headers and three link options. For a static executable, pair `crt1.o` with `libc.a` for a fixed address or `rcrt1.o` with `libc-pie.a` for a position-independent executable (PIE). For a [shared build](#load-a-shared-library), use `dcrt1.o`, `ld-npk.so.1` and `libnpkc.so.1`. It can [load plugins at runtime](#open-a-plugin-at-runtime), including Lua and SQLite C extensions. We test the same C source against glibc and musl, and keep [reproducers](research/findings.md) for things we learn about Nitpick along the way.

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

### Install a versioned sysroot and use pkg-config

Install into a dedicated non-system prefix (system prefixes like `/usr` are refused) to get a relocatable versioned sysroot, `pkg-config` files (`npklibc`, `npklibc-0.8.0`, `npklibc-pie`, `npklibc-shared`), SHA-256 manifests and toolchain wrappers (`npk-cc`, `npk-c++`, `npk-ld`, `npk-pkg-config`):

```sh
prefix=/tmp/npklibc-prefix
scripts/install.sh --prefix="$prefix" --verify
"$prefix/bin/npk-cc" -O2 examples/shout.c -o /tmp/shout
/tmp/shout hello sysroot
# HELLO SYSROOT
gcc -O2 $("$prefix/bin/npk-pkg-config" --cflags npklibc) examples/polar.c -lm \
    $("$prefix/bin/npk-pkg-config" --libs npklibc) -o /tmp/polar
/tmp/polar 3 4
# radius 5  angle 53.130102 degrees
scripts/uninstall.sh --prefix="$prefix"
```

Run `scripts/release.sh --verify-reproducible` to build a deterministic `build/release/npklibc-0.8.0-x86_64-linux-npk.tar.gz` bundle and verify two clean builds match byte for byte. See [sysroot and release packaging](docs/abi.md#versioned-sysroot-pkg-config-and-release-packaging).

### Run a position-independent executable

The [demo](examples/relocate.c) increments the same counter from a constructor and from `main`. It reaches the counter through a thread-local pointer. With address randomization enabled, the base should change between runs. The counter offset stays the same and the value is always 2.

```sh
gcc -std=c17 -O2 -fPIE -ffreestanding -fno-builtin -fno-stack-protector \
    -nostdinc -Iinclude -c examples/relocate.c -o build/relocate.o
"$LLVM_BIN/ld.lld" -static -pie --no-dynamic-linker -z text -z now -z relro \
    -z pack-relative-relocs --gc-sections -o build/relocate \
    build/O2/rcrt1.o build/relocate.o build/O2/libc-pie.a
build/relocate
build/relocate
```

The [Nitpick startup code](docs/abi.md#static-pie) relocates this single executable without an interpreter. Omit `-z pack-relative-relocs` for ordinary RELA entries. Both encodings work with LLD, GNU ld and npkld. See the [startup measurements](research/findings.md#n33--static-pie) for costs and executable sizes.

### Load a shared library

The [receipt program](examples/receipt.c) buys three pencils and two notebooks. [The pricing library](examples/price.c) calls `strcmp` in the shared libc. Linux starts our [ELF interpreter](docs/abi.md#shared-startup) to load both libraries before the program runs.

```sh
for name in price receipt; do
    gcc -std=c17 -O2 -fPIC -ftls-model=initial-exec -ffreestanding -fno-builtin \
        -fno-stack-protector -nostdinc -Iinclude -c "examples/$name.c" -o "build/$name.o"
done
"$LLVM_BIN/ld.lld" -shared -z now -z relro -z text -soname libprice.so \
    -o build/O2/libprice.so build/price.o
"$LLVM_BIN/ld.lld" -pie -z now -z relro -z text --allow-shlib-undefined \
    -dynamic-linker "$PWD/build/O2/ld-npk.so.1" -rpath '$ORIGIN' -o build/O2/receipt \
    build/O2/dcrt1.o build/receipt.o build/O2/libprice.so build/O2/libnpkc.so.1
build/O2/receipt
# 5 items, $8.00
```

Keep the quotes around `$ORIGIN`. They let the loader expand it to the executable's directory. The kernel uses the absolute interpreter path, so relink if you move the checkout. Use trusted libraries built for this ABI. Rebuild `dcrt1.o`, `ld-npk.so.1` and `libnpkc.so.1` together when upgrading. The [shared startup contract](docs/abi.md#shared-startup) now includes GNU symbol versions, library constructors and destructors, and dynamic TLS access in every thread.

### Open a plugin at runtime

Reuse `libprice.so` from the receipt example. [The quote program](examples/quote.c) links only against the shared libc, opens the pricing library by name and uses `dlsym` to find `price`. Keep the library open while using a returned pointer.

```sh
gcc -std=c17 -O2 -fPIC -ffreestanding -fno-builtin -fno-stack-protector \
    -nostdinc -Iinclude -c examples/quote.c -o build/quote.o
"$LLVM_BIN/ld.lld" -pie -z now -z relro -z text --allow-shlib-undefined \
    -dynamic-linker "$PWD/build/O2/ld-npk.so.1" -rpath '$ORIGIN' -o build/O2/quote \
    build/O2/dcrt1.o build/quote.o build/O2/libnpkc.so.1
build/O2/quote libprice.so
# notebook $3.25
```

After `scripts/test.sh`, try the [Lua and SQLite extension test](docs/testing.md#runtime-modules). Each engine loads a C extension, calls it twice and closes. The second round starts with fresh plugin state. Uppercase letters mark constructors and lowercase letters mark destructors.

```sh
plugins="$PWD/build/O2/modules-gcc-ld.lld"
"$plugins/apps" "$plugins/lua.so" "$plugins/sql.so"
# LlSsLlSs
```

Use ordinary PIC for plugins with thread-local data. The [runtime loader](docs/abi.md#runtime-modules) resolves all imports at open time. Static executables report a diagnostic through `dlerror`.

### Run a SQLite transaction

After `scripts/test.sh`, try the [inventory example](examples/inventory.sql). Run `python3 tests/shared_sqlite.py` for the [optional shared build](docs/testing.md#shared-startup), then use `build/O2/shared-sqlite-gcc/shell` in place of the static shell. Use `build/O2/sqlite3-pie-gcc` to run the same transaction under static PIE. It rolls back a sale of two notebooks, commits a sale of one pencil and prints the remaining stock. Prices are stored in cents.

```sh
build/O2/sqlite3-npklibc-gcc -batch -bail -init /dev/null :memory: < examples/inventory.sql
# eraser|8|$6.00
# notebook|6|$19.50
# pencil|11|$5.50
# total|25|$31.00
```

For the npkcee build, run `scripts/suite.sh` and substitute `build/suite/sqlite3-npklibc-npkcee`. Both shells have extension loading disabled. After both builds, `python3 research/sqlite_exchange.py` passes one database between all nine shell configurations. The [database tests](docs/testing.md#static-sqlite) also run two processes against a locked file, recover an interrupted transaction and check four simultaneous readers during eight commits.

### Count files in parallel

After `scripts/test.sh`, try the [parallel counter](examples/pcount.c). It counts lines, words separated by ASCII whitespace and bytes, in that order. Each worker reads one file. The main thread joins the workers, then prints the results in argument order.

```sh
printf 'hello Nitpick\n' >build/one.txt
printf 'a b\nc\n' >build/two.txt
build/O2/pcount-npklibc-gcc build/one.txt build/two.txt
# 1 2 14 build/one.txt
# 2 3 6 build/two.txt
```

[The pthread subset](docs/abi.md#pthread-lifecycle) supports creating, joining and detaching threads, caller-supplied stacks, scheduling attributes and thread-specific keys. The counter uses independent descriptors and private buffers. Workers can also [share the allocator and streams](docs/abi.md#shared-library-state) and select their own locale with `uselocale`.

### Pass buffers between workers

The [byte histogram](examples/histogram.c) reads standard input and prints each byte in hexadecimal with its count. Four workers share a three-slot queue. Mutexes protect the queue, and condition variables let readers sleep when it is empty and the producer sleep when it is full. Only the main thread prints.

```sh
printf 'abbccc' | build/O2/histogram-npklibc-gcc
# 61 1
# 62 2
# 63 3
```

[Process-private synchronization](docs/abi.md#pthread-synchronization) includes recursive, error-checking and robust mutexes, one-time initialization and timed condition waits. Rebuild and relink both `crt1.o` and `libc.a` when upgrading from an earlier thread package.

### Sort in parallel

[psort](examples/psort.c) takes signed decimal integers. Four C threads sort separate quarters and meet at a barrier. Two workers merge neighboring quarters, then one merges the halves after a second barrier.

```sh
build/O2/psort-npklibc-gcc 17 -5 6 6 1 -8 42
# -8 -5 1 6 6 17 42
```

The [thread interfaces](docs/abi.md#locks-barriers-and-semaphores) also support read-write locks, spin locks and unnamed semaphores in shared memory. [C atomics](docs/abi.md#c-threads-and-atomics) include a built-in fallback for larger structures.

### Share a page between processes

After `scripts/test.sh`, run [handoff](examples/handoff.c) with a pipe or a file.

```sh
printf 'red\nblue\n' | build/O2/handoff-npklibc-gcc
# 2 lines, 9 bytes
build/O2/handoff-npklibc-gcc-shared < README.md
```

The parent reads into a shared page. It sends the chunk length through a message queue. The child counts newlines and bytes, then posts a semaphore to let the parent reuse the page. All three names are unlinked before `fork`. The open handles keep the objects alive until the processes finish.

### Inspect a directory and run a POSIX shell

After `scripts/test.sh`, [manifest](examples/manifest.c) parses long options with `getopt_long`, queries `uname`, `statvfs`, `pathconf` and `confstr`, and lists entries with `scandir` or `nftw`. The same run builds untouched upstream `dash 0.5.12` against npklibc and uses it to execute both `dash`'s Autoconf `configure` script and `zlib`'s `./configure --static` inside a scratch sysroot.

```sh
build/O2/manifest-npklibc-gcc --flat --fs include/bits
# fs Linux namemax=255 firstpath=/bin
# clock.h
# file.h
# ...
build/O2/dash-build/src/dash -c 'x=40; echo $((x + 2))'
# 42
```

See the [shell and build contract](docs/abi.md#shell-and-build-utilities) and [gap classification](docs/abi.md#interface-gap-classification) for supported interfaces and open extensions.

### Cancel a worker

[The cancellation example in the tests](tests/cancel_wait.c) shows how to arrange cleanup around a wait. A worker locks a mutex, registers an unlock callback and waits on a condition. If the main thread calls `pthread_cancel`, the worker reacquires the mutex before running the callback. The joiner receives `PTHREAD_CANCELED`. See [cancellation points and fork handlers](docs/abi.md#cancellation-and-fork) for the supported calls and limits.

### Relay bytes through a local socket

After `scripts/test.sh`, pass a file through the [relay](examples/relay.c) and compare the result.

```sh
build/O2/relay-npklibc-gcc <build/O2/libc.a >build/echo.a
cmp build/O2/libc.a build/echo.a
```

The parent and child share a Unix socket pair. The parent uses `poll` to drain replies while it sends more input. At end of input it closes just the write direction and reads the remaining replies. This works with embedded zeroes and files larger than the socket buffers.

### Pass open files to a child

After `scripts/test.sh`, try [fdcat](examples/fdcat.c). The parent opens each input after the fork and sends the child a one-byte tag and a read-only descriptor over a Unix socket. The child reads from the received descriptor and copies the bytes to standard output. It never needs to reopen the path.

```sh
build/O2/fdcat-npklibc-gcc README.md LICENSE > build/received
cat README.md LICENSE | cmp - build/received
```

See [descriptor passing](docs/abi.md#vectors-and-messages) for how to size the control buffer and handle truncation.

### Resolve an endpoint

After `scripts/test.sh`, try [resolve](examples/resolve.c) with a numeric address and port. These examples run offline.

```sh
build/O2/resolve-npklibc-gcc 4 127.0.0.1 80
# 127.0.0.1 80 127.0.0.1
build/O2/resolve-npklibc-gcc 6 ::1 443
# ::1 443 ::1
```

The columns show the address, port and canonical name. Use `any` to request both families or `reverse` to require a hostname for a numeric endpoint. With names, results depend on the [local databases and DNS configuration](docs/abi.md#name-resolution). The [tests](docs/testing.md#name-resolution) supply their own files and loopback DNS servers.

### Try thread-local storage

After `scripts/test.sh`, the [freestanding C++ example](examples/tls.cpp) prints `OK` as three local `thread_local` objects are destroyed in reverse order. It uses the same static archive as the C examples, with no C++ library. The C headers also work in [larger freestanding C++ programs](docs/abi.md#c-programs).

```sh
build/O2/tls-cpp-gcc
# OK
```

C programs can use `_Thread_local` and GCC or Clang stack protection. The [tests](docs/testing.md#static-thread-local-storage) also run two workers with separate data and errors. These low-level checks use an independent Linux entry point. The [pthread tests](docs/testing.md#pthread-lifecycle) exercise the public interfaces.

### Run a Lua program

After `scripts/test.sh`, the static interpreter has all ten standard Lua libraries. It loads Lua source and bytecode. The separate [shared Lua build](#open-a-plugin-at-runtime) enables C modules.

```sh
printf 'ABA' | build/O2/lua-npklibc-gcc examples/bytes.lua
# 41	2
# 42	1
# total	3
```

The [byte counter](examples/bytes.lua) handles binary input, including NUL. After `scripts/suite.sh`, try the same pipeline with `build/suite/lua-npklibc-npkcee` to use the Nitpick compiler, archiver and linker.

### See what happens to 0.1

After `scripts/test.sh`, run [neighbors](examples/neighbors.c) to see which double the decimal input rounds to. The last hex digit changes by one between adjacent values.

```sh
build/O2/neighbors-npklibc-gcc 0.1
# below  0.099999999999999992  0x1.9999999999999p-4
# value  0.10000000000000001  0x1.999999999999ap-4
# above  0.10000000000000002  0x1.999999999999bp-4
```

### Convert Cartesian coordinates to polar form

After `scripts/test.sh`, try the [polar demo](examples/polar.c). `hypot` scales large inputs so a finite radius can survive even when squaring either coordinate would overflow. `atan2` keeps the quadrant and distinguishes the two sides of the negative axis.

```sh
build/O2/polar-npklibc-gcc 3 4
# radius 5  angle 53.130102 degrees
build/O2/polar-npklibc-gcc 1e300 1e300
# radius 1.4142136e+300  angle 45 degrees
build/O2/polar-npklibc-gcc -1 -0
# radius 1  angle -180 degrees
```

### Take both square roots of a complex number

The [roots demo](examples/roots.c) uses `sqrt` from [tgmath.h](include/tgmath.h). Its complex argument selects `csqrt`. The first root is the principal value. On the negative real axis the sign of the imaginary zero tells the library which side the input approached from.

```sh
build/O2/roots-npklibc-gcc 3 4
# 2+1i
# -2-1i
build/O2/roots-npklibc-gcc -4 -0
# 0-2i
# -0+2i
```

### Choose a locale

After `scripts/test.sh`, the [locale demo](examples/locale.c) shows which categories an application selects. The process starts in `C`. Passing the empty string to `setlocale` reads the environment.

```sh
build/O2/locale-gcc C
# LC_CTYPE=C  encoding=ANSI_X3.4-1968  max bytes=1
# LC_TIME=C  Thursday, 29 February 2024
LC_ALL= LANG=C.UTF-8 LC_CTYPE=C.UTF-8 LC_TIME=POSIX build/O2/locale-gcc
# LC_CTYPE=C.UTF-8  encoding=UTF-8  max bytes=4
# LC_TIME=C  Thursday, 29 February 2024
```

All three profiles use English calendar names, a decimal point and bytewise collation. `en_US.UTF-8` adds [US grouping, currency and responses](data/en_US.json). The [locale notes](docs/abi.md#locales) cover masks, snapshots, accepted names and per-thread selection. The C locale accepts ASCII. Both UTF-8 profiles add strict UTF-8 conversion and Unicode 17 character properties.

### Search a list of files

After `scripts/test.sh`, [findtext](examples/findtext.c) prints the filename, line number and text of each matching line. The first argument is an extended regular expression. Quote the second argument so npklibc expands the file patterns itself.

```sh
build/O2/findtext-npklibc-gcc '^int main\(' 'examples/find*.c'
# examples/findtext.c:35:int main(int argc,char **argv)
```

Use spaces between patterns and double quotes inside the list for a filename containing spaces. The program returns 0 for a match, 1 for no matches and 2 on error. [Word expansion](docs/abi.md#word-expansion) always rejects command substitution.

### Count UTF-8 text

The [UTF-8 example](examples/utf8.c) reads 2,048 bytes at a time and keeps a partial character across reads. After `scripts/test.sh`, try a mix of one-, two-, three- and four-byte characters.

```sh
printf 'Aé中🌍' | build/O2/utf8-gcc
# 10 bytes, 4 scalars, 3 letters, 6 cells
```

It counts individual Unicode scalars, alphabetic characters and the sum of positive `wcwidth` results. Combining characters and multi-character emoji can make the displayed width differ from that sum. Malformed or unfinished input produces a diagnostic and a nonzero exit status.

### Format wide text

The [temperature example](examples/temperatures.c) reads a Celsius value and a name on each line. It uses `fgetwc`, `wcstod`, `iswspace` and `wprintf`. It accepts up to 127 wide characters per record and reports the line number of a malformed entry.

```sh
printf '18.5 Montréal\n-2　東京\n' | build/O2/temperatures-gcc
# Montréal  18.5 °C
# 東京  -2.0 °C
```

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

### Walk a directory and compile a C program

After `scripts/test.sh`, the [directory walker](examples/walk.c) lists files in byte order without following symlinks. The pinned [chibicc](https://github.com/rui314/chibicc/tree/90d1f7f199cc55b13c7fdb5839d1409806633fdb) binary uses npklibc to run its compiler subprocess and the host GNU assembler. Link its output explicitly with our startup object and archive. With LLVM 20 on PATH, try this from the repository root.

```sh
build/O2/walk-npklibc examples
mkdir -p build/demo
printf '%s\n' 'int puts(const char *);' \
  'int main(void) { return puts("Hello from chibicc") < 0; }' >build/demo/hello.c
build/O2/chibicc-npklibc -c build/demo/hello.c -o build/demo/hello.o
ld.lld -static --gc-sections -o build/demo/hello \
  build/O2/crt1.o build/demo/hello.o build/O2/libc.a
build/demo/hello
# Hello from chibicc
```

## What works

| Area | Available today |
| --- | --- |
| ISO C17 | All 29 C17 standard headers plus [stdc-predef.h](include/stdc-predef.h) ([zero open C17 items](roadmap/inventory.md)), reconciled across GCC, Clang and `npkcee` |
| ISO C23 | [stdbit.h](include/stdbit.h), [stdckdint.h](include/stdckdint.h), `memset_explicit`, `free_sized`, `free_aligned_sized`, `memalignment`, `strfrom{f,d,l}`, `fesetexcept`, `fetestexceptflag`, `timespec_getres`, `nullptr_t`, `unreachable`, `*_WIDTH`, `PRIb*`/`PRIB*`/`SCNb*`, binary `%i`, QChar const-preserving generics. The [C23 math additions](docs/abi.md#c23-math-that-is-not-provided) such as `sinpi` and `roundeven` are not provided |
| POSIX options & extensions | [Support matrix](docs/posix-matrix.md) with zero open ledger rows: POSIX.1-2024 option groups and `sysconf`, LFS64 aliases (`dash --enable-glob` and native `stat64`/`glob64`/`open64`), `dladdr`/`dlinfo`, `GLOB_ALTDIRFUNC`/`GLOB_NOMAGIC`, `optreset`, `posix_close`, `posix_devctl`, `sigqueue`, `sockatmark`, `spawn` chdir actions, `<endian.h>`, `<net/if.h>`, `<search.h>`, System V IPC (`sys/{ipc,msg,sem,shm}.h`), `<syslog.h>`, `<fmtmsg.h>`, `<monetary.h>`, `<libintl.h>` (`.mo`), `<nl_types.h>` (`.cat`), `<utmpx.h>`, `<cpio.h>` and `<tar.h>` |
| SQLite host calls | [Local account lookup](include/pwd.h), [descriptor controls](include/sys/ioctl.h), [file timestamps](include/utime.h) and GNU `mremap` on Linux. See [scope and limits](docs/abi.md#sqlite-host-interfaces) |
| Runtime modules | [`dlopen`, `dlsym`, `dlclose` and `dlerror`](include/dlfcn.h) for the [shared runtime](docs/abi.md#runtime-modules) |
| C++ | The C headers in [freestanding C++ programs](docs/abi.md#c-programs), with `npk-c++` |
| Startup | Fixed and [position-independent](docs/abi.md#static-pie) static Linux entry, ELF constructor and finalizer arrays, `argc`, `argv`, `environ`, normal and quick exit handlers, immediate exits, `assert` and `abort` |
| Threads | [pthread.h](include/pthread.h) lifecycle, attributes, identities, keys, destructors, [cancellation, cleanup, thread signals and fork handlers](docs/abi.md#cancellation-and-fork), plus GNU `pthread_getattr_np` |
| POSIX IPC | [Shared memory, named semaphores and priority queues](docs/abi.md#posix-ipc-and-scheduling), [asynchronous reads, writes and list I/O](docs/abi.md#asynchronous-io), scheduling and CPU affinity |
| Synchronization | [Private mutexes, owner recovery, once and condition variables](docs/abi.md#pthread-synchronization), [read-write locks, spin locks, barriers and unnamed semaphores](docs/abi.md#locks-barriers-and-semaphores) |
| C concurrency | [threads.h](include/threads.h) and [stdatomic.h](include/stdatomic.h) |
| Networking | [IPv4, IPv6 and Unix sockets](docs/abi.md#sockets-and-readiness), [message batches and descriptor passing](docs/abi.md#vectors-and-messages), [numeric addresses and byte order](include/arpa/inet.h), [host and service lookup](include/netdb.h), `poll`, `select` and Linux `epoll` |
| Static TLS | [ELF initializers, zero fill, per-thread errno, stack guards and teardown](docs/abi.md#static-thread-local-storage) |
| Memory | `memcpy`, `memmove`, `memset`, `memcmp`, `memchr` |
| Allocation | `malloc`, `calloc`, `realloc`, `free`, `aligned_alloc`, `posix_memalign`, memory mappings and protection |
| Strings | Length, comparison, character and substring search, copy, duplication, concatenation, spans and tokenization in [string.h](include/string.h) |
| Utilities | Integer conversions, division, absolute values, `rand`, `srand`, `qsort` and `bsearch` |
| Environment | `getenv`, `setenv`, `unsetenv`, `putenv`, `clearenv` |
| Characters | All 14 byte classification and case conversion functions and their explicit locale forms in [ctype.h](include/ctype.h) |
| Locales | C, C.UTF-8 and en_US.UTF-8, [locale objects](include/locale.h), [category data](include/langinfo.h), `strcoll`, `strxfrm` and locale-specific calls |
| Unicode | [UTF-8 conversions](include/uchar.h), [wide strings and memory](include/wchar.h), [classification and case mapping](include/wctype.h), and display widths |
| Files | `open`, `openat`, `fcntl`, descriptor duplication, pipes, [vectored I/O and 64-bit offsets](docs/abi.md#vectors-and-messages), metadata, temporary files and [Linux error numbers](include/errno.h) |
| Streams | Byte and [wide streams](include/wchar.h), buffered I/O, positioning, pushback, dynamic lines, memory streams and unlocked byte calls in [stdio.h](include/stdio.h) |
| Floating point | Byte and wide input from `strtof` through `wcstold`, the [floating environment](include/fenv.h), classification, square roots, rounding, scaling and adjacent values in [math.h](include/math.h) |
| Real math | Exponentials, logs, powers, cube roots, hypotenuse, trig and inverse trig in all three precisions. See the [measured error bounds](research/real-math.md). |
| Special functions | Hyperbolic and inverse hyperbolic functions, error and gamma functions, `fma` and `remquo`, and the XSI [Bessel functions](docs/abi.md#bessel-functions-and-signgam) with `signgam` |
| Complex math | All 22 [complex families](include/complex.h) in three precisions, constructors and [type-generic calls](include/tgmath.h) |
| Formatted I/O | Byte and wide `printf` and `scanf` families, `va_list` forms, scansets, bounded output, `asprintf` and `dprintf` |
| Directories | Directory streams, relative operations, links, permissions, `realpath`, `getopt`, `fnmatch` and `glob` |
| Time | Clocks, sleep, interval timers, Gregorian calendar, selected local zone rules, `strftime`, `wcsftime` and `strptime` |
| Processes | Signals, alternate stacks, non-local jumps, `fork`, the exec family, waits, spawn actions, `system` and `popen` |
| Unix text | [Streaming character conversion](include/iconv.h), [basic and extended regular expressions](include/regex.h) and [word expansion](include/wordexp.h) within the [documented subset](docs/abi.md#unix-text) |
| Shell and build | [`getopt_long`](include/getopt.h), [`scandir`](include/dirent.h), [`nftw`](include/ftw.h), [`statvfs`](include/sys/statvfs.h), [`uname`](include/sys/utsname.h), [`times`](include/sys/times.h), [`flock`](include/sys/file.h), `lockf`, PTYs, job control, signal waits and [remaining POSIX utilities](docs/abi.md#shell-and-build-utilities) |
| Accounts | [Local users](include/pwd.h), [groups and membership](include/grp.h), enumeration and record I/O |
| System | User and group IDs, resource limits, selected `sysconf` queries and terminal modes |
| Diagnostics | C locale `strerror`, POSIX and GNU `strerror_r`, and `perror` |

Programs must be rebuilt against these headers. Keep the headers and objects in a private build directory, and never install over the system library. See the [supported interfaces](roadmap/coverage.md) and [startup and ABI notes](docs/abi.md).

**Recompile callers that use `fpos_t`.** It grew from 8 to 16 bytes so a saved position can hold both the file offset and the conversion state.

The nine [Stage 5 packages](roadmap/work.md#5-floating-point-locale-and-wide-interfaces) cover floating point, real and complex math, type-generic calls, built-in locales, multibyte conversion, wide I/O and [static Lua](docs/testing.md#static-lua). See the [math accuracy results](research/advanced-math.md), [wide I/O measurements](research/findings.md#n22--wide-streams-and-formatted-io) and [Lua measurements](research/findings.md#n23--lua-small-heap-spans-and-checked-shift-loops). The nine [Stage 6 packages](roadmap/work.md#6-concurrency-and-network-programs) cover static TLS, pthread lifecycle and synchronization, unnamed semaphores, C threads, atomics, cancellation, shared libc state, sockets, event waits, positioned and vectored I/O, message batches, ancillary data, [name resolution](docs/abi.md#name-resolution) and [static SQLite](docs/testing.md#static-sqlite). [Stage 7](roadmap/work.md#7-broader-unix-and-shared-libraries) adds static PIE, [shared startup and versioned lookup](docs/testing.md#shared-binding-and-lifecycle), dynamic TLS, library callbacks, [runtime modules](docs/testing.md#runtime-modules), [Unix text and account services](docs/testing.md#unix-text-and-accounts), [POSIX IPC, AIO and scheduling](docs/testing.md#posix-ipc-and-scheduling) and [shell and build utilities](docs/testing.md#shell-and-build-utilities) running `dash 0.5.12` and `configure` in a scratch sysroot. Binary compatibility with existing system libraries remains open.

## Test it

- `scripts/test.sh` runs the same checks as hosted CI. It verifies [the declaration-by-declaration profile ledger](roadmap/inventory.md) (99 headers, 4,019 declarations, none open), [the POSIX option-group and consumer matrix](docs/posix-matrix.md), 14-profile feature isolation, [hosted ISO C17 conformance](docs/testing.md#c17-conformance-and-compiler-headers) across all 29 C17 headers, [ISO C23 conformance, `-O2` `memset_explicit` retention and negative compile checks](docs/testing.md#c23-conformance-retention-and-negative-compile-checks), [POSIX option groups and GNU/BSD extensions](docs/testing.md#posix-option-groups-aliases-and-feature-isolation), [static baseline ISA auditing and native/SSE2 guard-page checks](docs/testing.md#performance-guards-and-fallback-cpu), [reproducible sysroot packaging, `pkg-config`, sample rebuilds and clean uninstall](docs/testing.md#sysroot-packaging-and-release-verification), [multi-target ABI and binary-compatibility probes](docs/testing.md#multi-target-abi-and-binary-compatibility-probes) and compiler-header reconciliation across GCC and Clang. It also needs Clang, the C++ front ends for both compilers, `pkg-config`, curl, tar, dpkg-deb, make, MPFR 4 and GNU MPC (`libmpfr.so.6` and `libmpc.so.3` for the Python oracles) and glibc development files with the static archive. It verifies downloads of musl, QOI, xxHash, zlib, chibicc, Lua, SQLite and dash. Python needs its standard `sqlite3` module for an independent check of reopened files. Process tests use `/bin/sh`, GNU `as`, `/proc/self/fd` and a pseudo-terminal. Worker tests need Linux `clone` and futexes. IPC tests use writable tmpfs at `/dev/shm`, POSIX message queues, netlink and the process’s allowed CPU set.
- `scripts/suite.sh` builds and debugs the example with the six sister tools when their binaries are available in adjacent checkouts or on PATH. It builds the interpreter and shared libc with npkld and runs the shared tests with npkcee callers. It also needs the test dependencies above and permission to trace child processes. It compares npkcee and GCC builds of the same tests, image filter, checksum utility, minigzip, directory walker, manifest, chibicc and `dash 0.5.12` (including `dash` running `configure` and building `zlib`). It runs the Lua language tests and byte counter under npkcee, plus the SQLite engine, shell and transaction tests. The local thread checks include the histogram and parallel sort.
- `scripts/bench.sh` measures byte operations, allocation, file streams, formatting, scanning, real number conversion, real and complex math, system calls, locale operations, collation, UTF-8 conversion, wide streams and formatting, character properties, calendar conversion, filename matching, Lua workloads, [static TLS](research/findings.md#n24--static-tls), [pthread lifecycle](research/findings.md#n25--pthread-lifecycle), [synchronization](research/findings.md#n26--pthread-synchronization), [barriers and semaphore handoffs](research/findings.md#n27--locks-barriers-and-semaphores), [shared library costs](research/findings.md#n28--cancellation-and-shared-state), [socket and address conversion costs](research/findings.md#n29--networking), [vectors and messages](research/findings.md#n30--vectors-and-messages), [endpoint lookups](research/findings.md#n31--name-resolution), [SQLite and its byte operations](research/findings.md#n32--static-sqlite), [shared startup](research/findings.md#n34--shared-startup), [shared TLS access](research/findings.md#n35--shared-binding), [runtime loading](research/findings.md#n36--runtime-modules), [iconv and regular expressions](research/findings.md#n37--unix-text), [IPC and asynchronous reads](research/findings.md#n38--posix-ipc), [shell and build utilities](research/findings.md#n39--shell-utilities-and-compiler-library-attributes), [SIMD dispatch, allocator `tcache` and stream hot paths](research/findings.md#n44--byte-and-string-simd-dispatch-allocator-tcache-and-stream-hot-paths) and Nitpick string construction separately. See the [first measurements](research/findings.md) and [test procedure](docs/testing.md).

## Where it fits

[npkcee](https://github.com/shaglama/npkcee) compiles C, [npkasm](https://github.com/shaglama/npkasm) assembles startup code, [npkar](https://github.com/shaglama/npkar) builds the archive and [npkld](https://github.com/shaglama/npkld) links the executable. [npkmake](https://github.com/shaglama/npkmake) drives that build and [npkdebug](https://github.com/shaglama/npkdebug) stops at `main`.

The [roadmap](roadmap/README.md) completes all 75 packages across hosted C17, C23, POSIX.1-2024, performance tuning, reproducible sysroot packaging and [multi-target / binary-compatibility feasibility](docs/feasibility.md). The [program survey](research/README.md) explains the priorities. See [coverage](roadmap/coverage.md) and the [profile inventory](roadmap/inventory.md) for the declaration-by-declaration status (zero open rows), and the [work list](roadmap/work.md) for dependencies and acceptance tests.

[Apache License 2.0](LICENSE). The [Unicode data](data/unicode-17.txt) is distributed under the [Unicode License v3](data/UNICODE-LICENSE.txt).
