# Implementation queue

Read each row as an ID, the IDs it needs, the current state, a change and the evidence required to close it. A dash means no prerequisite. Use `open`, `active`, `blocked` or `done`. Keep rows in dependency order. Each stage carries forward the tests from earlier stages. When a row needs several reviews, split it and preserve its downstream dependencies.

## 0. First static executable

| ID | Needs | State | Deliver | Exit test |
| --- | --- | --- | --- | --- |
| 001 | - | done | Bootstrap pinned npkc and LLVM, check the plan | Cold and cached verification, reject corrupt input and broken dependency |
| 002 | 001 | done | Typed C entry wrappers and deterministic archive | Reject a changed IR signature, allowlist exports and inspect undefined symbols |
| 003 | 002 | done | crt1, stack limit, argv, envp, immediate termination | Check aligned C entry, argv sentinels, returned status and deliberate trap |
| 004 | 003 | done | memcpy, memmove, memset, memcmp, memchr | Sweep overlap directions, canaries, unsigned bytes, alignment and exact bounds |
| 005 | 004 | done | Length, comparison, search and copy of byte strings | Match both references through NUL, count limits, high bytes and guard pages |
| 006 | 003 | done | Single-thread errno, read, write, close | Pipe echo including embedded NUL, EOF, bad descriptor and errno preservation |
| 007 | 003 | done | C locale ctype functions | Match all unsigned bytes and EOF after predicate normalization |
| 008 | 004 005 006 007 | done | Static C demo using suite tools | Check exact stdout and status, inspect ELF, run at O0 and O2 |
| 009 | 005 | done | Local baseline and language probes | Report both native libraries and scan across the 2048 byte boundary |

## 1. Allocation, environment and scalar conversions

| ID | Needs | State | Deliver | Exit test |
| --- | --- | --- | --- | --- |
| 101 | 008 | done | LP64 limits, integer types, feature macros and header ownership | Compare sizeof, alignof, offsetof and type identities across three compilers |
| 102 | 101 | done | mmap and munmap substrate, checked rounding and page size from auxv | Unaligned offsets, overflow, address-space limit, guard faults and unmapping |
| 103 | 102 | done | malloc and free with direct mappings and explicit zero-size policy | Trace sizes and alignment through max_align_t, force ENOMEM and check leaks |
| 104 | 103 | done | calloc, realloc, aligned_alloc, posix_memalign | Product overflow, prefix preservation, failed resize keeps old allocation, errno rules |
| 105 | 104 | done | Small size classes, reuse, coalescing and large allocation policy | Replay random lifetimes against a shadow heap, track RSS and calls to kernel |
| 106 | 104 | done | getenv, environ, putenv, setenv, unsetenv and clearenv | Check inherited and empty values, aliasing and injected allocation failure |
| 107 | 007 101 | done | strtol family, intmax, atoi family and C23 base prefixes | All bases, no digits, end pointer, signed extrema, saturation and ERANGE |
| 108 | 104 | done | strdup, strndup, spans, tokenization, concatenation and substring search | Match offsets and writes, adversarial repeated prefixes, independent strtok_r state |
| 109 | 101 | done | abs, div families, rand, srand, bsearch and qsort | Check signed division, seed replay, duplicates, awkward widths and callbacks |
| 110 | 104 106 | done | atexit, quick_exit, exit, assert and abort | Child harness checks LIFO order, recursion, NDEBUG, signal and status |
| 111 | 105 107 108 109 110 | done | Option-driven in-memory filter and QOI without stdio | Rebuild from source, decode and encode a tiny image, compare pixels and failure cleanup |

## 2. Descriptors to streams

| ID | Needs | State | Deliver | Exit test |
| --- | --- | --- | --- | --- |
| 201 | 101 | done | open, openat, creat, lseek, fcntl, dup family and pipe | Probe variadic mode, close-on-exec, offsets beyond 4 GiB, short writes and nonblocking pipes |
| 202 | 201 | done | stat family, access, umask, truncate, unlink, rename and temporary files | Compare layouts and metadata, symlinks, sparse files and exclusive creation |
| 203 | 104 201 | done | Opaque FILE, stdin, stdout, stderr, fopen, fdopen, fclose | Check mode grammar, append, ownership on failure, descriptor reuse and leak counts |
| 204 | 203 110 | done | fread, fwrite, fflush, setvbuf and exit flushing | Force split items, full pipe, delayed errors, line buffering and update-stream switches |
| 205 | 204 | done | getc, putc families, fgets, fputs, puts, ungetc and status flags | Distinguish EOF from 0xff, pushback, clearerr, bounded input and unterminated final line |
| 206 | 205 | done | ftell, fseek, fgetpos, fsetpos, rewind, freopen and fileno | Logical offsets after read-ahead and pushback, append seeks, failed reopen and ESPIPE |
| 207 | 206 | done | getline, getdelim, tmpfile, fmemopen and open_memstream | Embedded zeros, growth, borrowed buffers, final NUL and exhaustion |
| 208 | 202 207 111 | done | Copy program and QOI file round trip | Compare file bytes, outputs after close and truncated-input behavior against both libraries |

## 3. Common formatting and diagnostics

| ID | Needs | State | Deliver | Exit test |
| --- | --- | --- | --- | --- |
| 301 | 101 | done | SysV va_list reader and callback probes | Mix GP, FP, long double, promoted narrow values and stack spills, verify va_copy |
| 302 | 301 107 | done | Integer, string, character and pointer rendering to a bounded sink | Width, precision, flags, alternate forms, truncation and zero-size destination |
| 303 | 302 204 | done | printf family, v forms, dprintf and allocated sinks | Formatting versus output errors, length modifiers, percent-n, partial output and overflow |
| 304 | 107 205 301 | done | scanf family for integers, bytes and scansets | Suppression, field widths, EOF, assignment count, unconsumed bytes and percent-n |
| 305 | 205 | done | strerror, perror, error tables and reentrant variants | Known and unknown values, short buffers and stream failures in C locale |
| 306 | 303 304 305 208 | done | xxHash utility and zlib minigzip | Native test vectors, binary pipes, file round trips and damaged inputs |

## 4. Processes, time and filesystem utilities

| ID | Needs | State | Deliver | Exit test |
| --- | --- | --- | --- | --- |
| 401 | 202 | done | Directories, links, permissions, ownership, cwd and *at calls | Walk a sandbox with long names, symlinks, renamed parents and vanished entries |
| 402 | 401 108 | done | getopt, basename, dirname, realpath, fnmatch and glob | Escapes, leading dots, option termination, symlink loops and sorted results |
| 403 | 101 | done | clock_gettime, timespec_get, time, difftime, sleep and timers | Compare resolution, monotonic ordering, EINTR remainder and overflow |
| 404 | 403 | done | UTC calendar, local zones, mktime, strftime and parsing | Leap centuries, negative epochs, 2038, DST folds and pinned zone transitions |
| 405 | 003 | done | Signal masks, actions, raise, alternate stack and restorer | Deliver to isolated children, test masks, reentry and interrupted I/O |
| 406 | 405 | done | setjmp, longjmp and signal-preserving forms | Callee-saved registers, zero maps to one, nested jumps and restored mask |
| 407 | 201 405 106 | done | fork, exec family, wait, spawn, system and popen | Child environment, PATH lookup, descriptor actions, statuses and no zombies |
| 408 | 401 403 | done | IDs, groups, resources, sysconf, terminal modes and isatty | Unprivileged failures, limits and pseudo-terminal round trip |
| 409 | 306 402 404 406 407 408 | done | Directory walker and chibicc driver | Rebuild, preprocess, compile and run a fixture, compare diagnostics and exit status |

## 5. Floating point, locale and wide interfaces

| ID | Needs | State | Deliver | Exit test |
| --- | --- | --- | --- | --- |
| 501 | 101 | done | float.h, classification, fenv and elementary libm | Verify signed zero, subnormals, exception flags, rounding modes and x87 precision |
| 502 | 501 107 | done | Decimal and hex strtof, strtod and strtold | Compare hard ties, halfway neighbors, huge exponents, end pointer and range against MPFR |
| 503 | 502 303 304 | done | Floating printf and scanf conversions | Round trips, ties, hex, signed zero, special values, precision limits and stream errors |
| 504 | 501 | done | Exponential, logarithmic, power and trigonometric families | Publish per-type error bounds and worst inputs against high precision at range boundaries |
| 505 | 504 | done | Hyperbolic, special, complex and type-generic mathematics | Check poles, branch cuts, infinities, dispatch and exception behavior by function |
| 506 | 007 104 | done | C and UTF-8 locale objects, localeconv, collation and time categories | Isolated state, category switches, invalid locale and consistent transformation keys |
| 507 | 506 | done | uchar, multibyte conversion, wide classification and string routines | Split every UTF-8 length, invalid sequences, reset state, WEOF and surrogate handling |
| 508 | 507 503 | done | Wide streams, orientation, wide formats and numeric conversions | Mixed orientation refusal, stateful seeks, code point counts and EILSEQ |
| 509 | 409 504 503 506 | done | [Lua without dynamic modules](../docs/testing.md#static-lua) | Run language tests under fixed locale and timezone, log each omitted module and reason |

## 6. Concurrency and network programs

| ID | Needs | State | Deliver | Exit test |
| --- | --- | --- | --- | --- |
| 601 | 405 104 | done | [Static TLS image, guards, per-thread errno and teardown](../docs/testing.md#static-thread-local-storage) | Independent aligned initializers, zero fill, stack trap and destructor order |
| 602 | 601 | done | [pthread lifecycle, attributes, join, detach, self and keys](../docs/testing.md#pthread-lifecycle) | Race startup and exit, reuse IDs, bound mappings and count destructors |
| 603 | 602 | done | [Futex locks, mutex attributes, once and condition variables](../docs/testing.md#pthread-synchronization) | Contention, timeout clocks, spurious wakeups and lost wakeup stress |
| 604 | 603 | done | [Read-write locks, barriers, spin locks, unnamed semaphores, C threads and atomics](../docs/testing.md#locks-barriers-and-semaphores) | Bounded litmus tests, try paths, alignments, shared mappings and reference cancellation points |
| 605 | 604 407 204 105 506 | done | [Cancellation, cleanup, atfork and shared-state audit](../docs/testing.md#cancellation-and-shared-state) | Target cancellation points including [semaphore waits](../tests/sem_cancel.c), concurrent alloc, locale, environment, streams, fork and signal delivery under pressure |
| 606 | 201 403 605 | done | [Sockets, numeric addresses, poll, select and epoll](../docs/testing.md#sockets-and-readiness) | IPv4, IPv6 and Unix sockets, nonblocking connect, deadlines, cancellation, half close and [full-duplex relay](../examples/relay.c) |
| 607 | 606 104 | done | [Vectored and positioned I/O, messages, batches and ancillary data](../docs/testing.md#vectors-and-messages) | [Descriptor transfer](../examples/fdcat.c), truncation, scatter boundaries, shared offsets, cancellation and a 10,000-operation file model |
| 608 | 606 605 | done | [Host and service lookup, getaddrinfo, getnameinfo and DNS](../docs/testing.md#name-resolution) | [Resolve an endpoint](../examples/resolve.c), 2,048 numeric round trips, private databases, offline UDP and TCP, malformed replies, deadlines, cancellation and cleanup |
| 609 | 605 607 504 503 401 | done | [Static SQLite engine and shell with extension loading disabled](../docs/testing.md#static-sqlite) | [Inventory demo](../examples/inventory.sql), transactions, cross-process locks, hot journal recovery, four WAL readers, checkpoint and independent comparison of all reopened rows |

## 7. Broader Unix and shared libraries

| ID | Needs | State | Deliver | Exit test |
| --- | --- | --- | --- | --- |
| 701 | 601 202 | done | [Static PIE startup before the first C call](../docs/abi.md#static-pie) | [Randomized bases, RELA and RELR, TLS, constructor and finalizer order, RELRO, rejected metadata and the SQLite shell](../docs/testing.md#static-pie) |
| 702 | 701 | done | [PIC shared libc, ELF interpreter, dependencies and search paths](../docs/abi.md#shared-startup) | [Three linkers, eager relocations, TLS, search order, missing dependencies, cycles and aliases](../docs/testing.md#shared-startup) |
| 703 | 702 605 | done | [Symbol lookup, versions, dynamic TLS, constructors and destructors](../docs/abi.md#shared-binding-and-lifecycle) | [Interposition order, late thread access, teardown and invalid ELF fixtures](../docs/testing.md#shared-binding-and-lifecycle) |
| 704 | 703 | done | [dlopen, dlsym, dlclose, dlerror and module integration](../docs/abi.md#runtime-modules) | [Lua and SQLite reload, reference counts, dependency cycles, TLS reuse and per-thread errors](../docs/testing.md#runtime-modules) |
| 705 | 605 408 | done | [Account records, US locale data, iconv, regex and word expansion](../docs/abi.md#unix-text) | [Private databases, 729 locale combinations, conversion retries, match spans, disabled command substitution](../docs/testing.md#unix-text-and-accounts) and [findtext](../examples/findtext.c) |
| 706 | 607 605 | done | [POSIX shared memory, named semaphores, message queues, AIO and scheduling](../docs/abi.md#posix-ipc-and-scheduling) | [Cross-process visibility, unlink lifetime, notifications, timeouts, cancellation and resource refusal](../docs/testing.md#posix-ipc-and-scheduling) and [handoff](../examples/handoff.c) |
| 707 | 705 706 608 | done | [POSIX shell and build utilities, dash 0.5.12 and scratch sysroot configure](../docs/abi.md#shell-and-build-utilities) | [Differential utility tests, manifest, dash across link modes, self-hosted dash and zlib configure and gap ledger](../docs/testing.md#shell-and-build-utilities) and [manifest](../examples/manifest.c) |

## 8. Completeness and performance review

| ID | Needs | State | Deliver | Exit test |
| --- | --- | --- | --- | --- |
| 801 | 101 | done | [Inventory all profile declarations and feature guards](../roadmap/inventory.md) | [Machine-checked 98-header, 1,889-declaration ledger, 100% export accounting, strict C17 hygiene and 14-profile isolation across GCC, Clang and npkcee](../docs/testing.md#profile-inventory-and-feature-guards) |
| 802 | 801 505 508 604 | done | [Close C17 gaps and reconcile compiler headers](../docs/abi.md#c17-conformance-and-compiler-headers) | [All 29 ISO C17 headers and 1,123 C17 declarations tested across GCC, Clang and npkcee, compiler-header reconciliation and zero open C17 entries](../docs/testing.md#c17-conformance-and-compiler-headers) |
| 803 | 802 | done | [C23 delta including stdbit, stdckdint, sized free and explicit clearing](../docs/abi.md#c23-delta) | [Zero open C23 ledger rows across 16 headers ([math additions not provided](../docs/abi.md#c23-math-that-is-not-provided)), versioned namespaces, binary %i and strfrom*, hosted -O2 memset_explicit retention, sized-free traps and 56 negative compile checks across Clang, GCC and npkcee](../docs/testing.md#c23-conformance-retention-and-negative-compile-checks) |
| 804 | 801 707 704 | done | [POSIX option groups and prioritized GNU and BSD additions](../docs/posix-matrix.md) | [Published option-group, LFS64 alias and consumer matrix, 16 new headers, 128 public additions, zero open inventory rows, explicit unsupported option records and 14-profile isolation across GCC, Clang and npkcee](../docs/testing.md#posix-option-groups-aliases-and-feature-isolation) |
| 805 | 009 111 208 | done | [Tune byte operations, allocator and stream hot paths as they land](../docs/abi.md#performance-dispatch-and-runtime-tuning) | [Paired baseline, AVX2, SSE2 fallback, code size, guard-page ISA audit and SQLite/Lua/zlib results](../research/findings.md#n44--byte-and-string-simd-dispatch-allocator-tcache-and-stream-hot-paths) and [performance guards](../docs/testing.md#performance-guards-and-fallback-cpu) |
| 806 | 803 804 805 509 609 | done | [Versioned sysroot, pkg-config and toolchain release scripts](../docs/abi.md#versioned-sysroot-pkg-config-and-release-packaging) | [Two clean builds produce byte-identical tarballs, temporary-prefix and DESTDIR install, pkg-config, out-of-tree sample rebuilds across static/PIE/shared/C++/C23/npkcee, multi-version rollback and clean uninstall](../docs/testing.md#sysroot-packaging-and-release-verification) |
| 807 | 806 | done | [Evaluate i386, time64, other targets and binary compatibility](../docs/feasibility.md) | [Explicit feasibility record per ABI with verified tool gaps, runnable 5-target Clang/LLVM split-stack and 30-type glibc/musl binary-compatibility probes and maintenance cost](../docs/testing.md#multi-target-abi-and-binary-compatibility-probes) |
