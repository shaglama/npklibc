# Library coverage

Count a function only when its declaration, definition and observable behavior are checked. The table groups the initial surface by package. Package 801 provides the machine-checked declaration-by-declaration ledger in [inventory.md](inventory.md) and [inventory.json](inventory.json). A header appearing here never implies it is complete.

## Current scope

Stages 0 through 5 cover the static, single-threaded Linux x86-64 target. The [export check](../tests/run.py) lists the exact symbols, including private ABI support. [Runtime notes](../docs/abi.md) describe storage, error handling and exit policies. The C17 areas exercised include 7.2–7.8, 7.11–7.12, 7.16, 7.18–7.22, 7.24–7.25 and 7.28–7.30. All remain subject to a full profile audit.

| Caller profile | What the headers expose |
| --- | --- |
| Strict C17 | Standard names from the available headers. Integer conversion uses the traditional prefixes. Includes compiler-backed `stdarg.h`, byte, integer and floating-point formatting and scanning, `strerror`, `perror`, `system`, signal and jump primitives, and calendar conversion. LP64 fast integer typedefs use the same widths as the exact types. |
| C2x and C23 | Full hosted C23 library delta (`stdbit.h`, `stdckdint.h`, all 15 `__STDC_VERSION_*_H__` macros, `memset_explicit`, `free_sized`, `free_aligned_sized`, `memalignment`, `strfrom{f,d,l}`, `fesetexcept`, `fetestexceptflag`, `timespec_getres`, `TIME_{MONOTONIC,ACTIVE,THREAD_ACTIVE}`, `nullptr_t`, `unreachable`, `*_WIDTH`, `*_NORM_MAX`/`*_SNAN`, `atomic_char8_t`, `PRIb*`/`PRIB*`/`SCNb*`, binary `0b`/`0B` in `strto*`/`wcsto*` and `%i` scanning, variadic `assert(...)`, all 11 QChar const-preserving generics, `strdup`, `strndup`, `memccpy`, `gmtime_r`, `localtime_r`, `timegm`, `char8_t`, `mbrtoc8`, `c8rtomb`) with removed C17 macros hidden. |
| `_POSIX_C_SOURCE=200809L` | Adds `setenv`, `unsetenv`, `posix_memalign`, `strtok_r`, `strnlen`, `strdup`, `strndup`, `SSIZE_MAX`, `mkstemp`, `mkdtemp`, `fdopen`, `fileno`, `fseeko`, `ftello`, `renameat`, `getline`, `getdelim`, `fmemopen`, `open_memstream`, `open_wmemstream`, `wcsftime_l`, `dprintf`, `vdprintf`, `popen`, `pclose`, recursive stream locks, unlocked byte I/O, signal actions, POSIX clocks and the integer-returning `strerror_r`. |
| `_GNU_SOURCE` | Also exposes `putenv`, `clearenv`, `getpagesize`, `mkostemp`, `pipe2`, `dup3`, pipe sizing commands, anonymous mapping flags, `asprintf`, `vasprintf`, `execvpe`, `realpath`, `strptime`, `timegm` and the pointer-returning `strerror_r`. Other profiles have only partial support. |

Define feature macros before any include. The compiler supplies fundamental type macros and `__builtin_offsetof`. The library supplies the headers. Neither a complete hosted profile nor a drop-in replacement for a system sysroot is available yet.

The [file control header](../include/fcntl.h) covers opening, access and status flags, descriptor duplication, advisory record locks and pipe sizing. The [stat header](../include/sys/stat.h) follows the Linux x86-64 kernel layout. [Standard streams](../include/stdio.h) support byte and wide orientation, four bytes of pushback and per-stream conversion state. The ordinary stream APIs use recursive ownership. The [stream contract](../docs/abi.md#files-and-streams) describes supported modes, buffering and ownership.

[Formatted I/O](../docs/abi.md#formatted-io) covers sequential arguments, byte and wide strings, integer fields and real numbers. Conversion support is partial. The Linux error table covers 0 through 133 except unassigned 41 and 58. Unknown numbers use a decimal fallback. The `strerror` scratch area remains process-wide. The raw `va_list` reader supports general-purpose slots, double slots and long double stack alignment. Aggregate and vector varargs remain open.

[Stage 4](work.md#4-processes-time-and-filesystem-utilities) adds directory streams, links and metadata, C locale patterns, clocks and timers, signals, process creation, process attributes and terminal I/O. See [directory ownership and globbing](../docs/abi.md#directories-and-patterns), [zone limits](../docs/abi.md#time-and-calendar) and [process conventions](../docs/abi.md#signals-and-processes). This is a subset of POSIX.1. The [system tests](../docs/testing.md#stage-4-evidence) include two application builds and a direct assembly caller.

[Floating-point support](../docs/abi.md#floating-point-formats-and-environment) includes `float.h`, `fenv.h`, `strtof`, `strtod`, `strtold`, `atof` and the floating-point format families. [math.h](../include/math.h) exposes classification and comparison macros and float, double and long double forms of square root, absolute value, sign copying, min/max, positive difference, integer rounding, scaling, adjacent values, exponent and fraction extraction, NaN construction, `fmod` and `remainder`. These link from `libc.a`.

[Package 504](../research/real-math.md) adds the float, double and long double forms of `exp`, `exp2`, `expm1`, `log`, `log2`, `log10`, `log1p`, `pow`, `cbrt`, `hypot`, `sin`, `cos`, `tan`, `asin`, `acos`, `atan` and `atan2`. These cover the circular and inverse circular functions in C17 7.12.4, additional operations in 7.12.6 and the rest of 7.12.7. The [implementation notes](../docs/abi.md#real-functions) describe ranges and exception handling.

[Package 505](../research/advanced-math.md) covers the hyperbolic and inverse hyperbolic families, error and gamma functions, `fma` and `remquo` in all three formats. [complex.h](../include/complex.h) provides the 22 complex families of C17 7.3, the imaginary unit and the three constructors. [tgmath.h](../include/tgmath.h) selects real or complex calls by argument type under 7.25. Optional imaginary types, a full special-value and exception audit, and C23 extensions remain open.

[Package 506](../docs/abi.md#locales) adds the C17 [locale interfaces](../include/locale.h), six category masks, `locale_t` selection and snapshots, [language information](../include/langinfo.h), bytewise collation and transformation keys. Both built-in profiles share their numeric, monetary, byte classification and calendar data. The active codeset and `MB_CUR_MAX` follow `LC_CTYPE`. Locale selection controls the encoding used by the conversion functions.

[Package 507](../docs/abi.md#multibyte-and-wide-characters) covers the C17 multibyte and Unicode conversion functions, wide strings and arrays, and all twelve wide classes with simple case mapping and descriptors. POSIX 2008 and X/Open 700 add bounded restartable conversion, explicit locale forms, wide string helpers and case-insensitive comparison. X/Open 700 and GNU include `wcwidth` and `wcswidth`. The GNU profile also includes `wmempcpy`, `wcschrnul`, `wcswcs` and the UTF-8 unit calls from C23.

[Package 508](../docs/abi.md#stream-state) adds C17 wide stream I/O, orientation, all six wide formatted operations and their `va_list` variants, byte-format wide character fields, integer and real wide conversions and `wcsftime`. POSIX adds `open_wmemstream` and `wcsftime_l`. The GNU profile includes explicit-locale numeric conversions. The C23 profile enables binary prefixes for wide integer conversions. The new [position type](../include/stdio.h) requires recompiling users of `fpos_t`.

[Package 509](../docs/testing.md#static-lua) runs the static Lua 5.4.7 interpreter, including all ten built-in libraries. The POSIX 1995, X/Open 500 and GNU profiles expose `flockfile`, `ftrylockfile`, `funlockfile`, `getc_unlocked`, `getchar_unlocked`, `putc_unlocked` and `putchar_unlocked`. Package 605 adds concurrent ownership tests. Package 704 covers loading C modules.

[Package 601](../docs/abi.md#static-thread-local-storage) supports C17 `_Thread_local` in the static executable, a per-thread `errno` and kernel error, compiler stack guards and local C++ thread destructor registration. The [worker tests](../docs/testing.md#static-thread-local-storage) exercise private lifecycle hooks. The private Linux fixture remains an independent check of that ABI.

[Package 602](../docs/abi.md#pthread-lifecycle) adds 29 [pthread.h](../include/pthread.h) functions. The 28 POSIX names cover lifecycle, thread identity, attributes and thread-specific data. `_GNU_SOURCE` adds `pthread_getattr_np`. [sched.h](../include/sched.h) supplies the scheduling policy constants and priority structure used by attributes. Four thread limit queries are available through [unistd.h](../include/unistd.h). The [parallel counter](../examples/pcount.c) uses separate descriptors and buffers.

[Package 603](../docs/abi.md#pthread-synchronization) adds 32 functions in `pthread.h`. They cover private mutexes, their attributes and owner recovery, one-time initialization, condition variables and their attributes. The [byte histogram](../examples/histogram.c) passes buffers through a bounded queue. POSIX 2024, X/Open 800 and GNU profiles expose `pthread_mutex_clocklock` and `pthread_cond_clockwait`. The two GNU static mutex initializers require `_GNU_SOURCE`. Process sharing and priority protocols other than `PTHREAD_PRIO_NONE` return `ENOTSUP`.

[Package 604](../docs/testing.md#locks-barriers-and-semaphores) adds 27 pthread calls for read-write locks, spin locks, barriers and attributes. These locks, barriers and the eight [unnamed semaphore calls](../include/semaphore.h) can operate across processes using shared mappings. The package also adds `sched_yield`, all 25 C thread functions in [threads.h](../include/threads.h), the [atomic header](../include/stdatomic.h), six addressable flag and fence functions and nine out-of-line compiler helpers. The [parallel sort](../examples/psort.c) combines C threads with a reusable pthread barrier.

[Package 605](../docs/testing.md#cancellation-and-shared-state) adds `pthread_cancel`, `pthread_testcancel`, `pthread_setcancelstate`, `pthread_setcanceltype`, `pthread_atfork` and paired cleanup macros in [pthread.h](../include/pthread.h). [signal.h](../include/signal.h) exposes `pthread_kill` and `pthread_sigmask` with POSIX 1995, X/Open 500 or GNU visibility. The [cancellation points](../docs/abi.md#cancellation-and-fork) and [shared state rules](../docs/abi.md#shared-library-state) cover the static target. A full audit of optional cancellation points, signal safety and remaining process-wide data belongs to 804.

[Package 606](../docs/testing.md#sockets-and-readiness) covers [Linux socket calls and waits](../docs/abi.md#sockets-and-readiness), IPv4 and IPv6 text conversion, byte order and legacy IPv4 functions. Tests use the loopback interfaces and Unix sockets. See the [binary relay](../examples/relay.c) for partial transfers and half close.

[Package 607](../docs/testing.md#vectors-and-messages) adds [positioned and vectored I/O](../include/sys/uio.h), six large-file aliases, socket messages and batches, descriptor passing, peer credentials and timestamps. See the [header profiles and control buffer layout](../docs/abi.md#vectors-and-messages) and [fdcat](../examples/fdcat.c).

[Package 608](../docs/testing.md#name-resolution) adds [netdb.h](../include/netdb.h), numeric and local name lookup, DNS over UDP and TCP, and legacy host and service results in thread-local storage. See the [resolver limits](../docs/abi.md#name-resolution) and [resolve](../examples/resolve.c).

[Package 609](../docs/testing.md#static-sqlite) runs the [inventory transaction](../examples/inventory.sql) in a static SQLite shell, then exercises locking, recovery and WAL snapshots through the C API. The [host interfaces](../docs/abi.md#sqlite-host-interfaces) include local user lookup, descriptor controls, mapping changes and file timestamps. See [measurements and compiler feedback](../research/findings.md#n32--static-sqlite).

### Stage 6 inventory

| Status | Evidence and remaining boundary |
| --- | --- |
| Verified in these builds | Static TLS, private pthread synchronization, thread lifecycle and cancellation, C threads, loopback sockets, descriptor passing, the resolver corpus and [SQLite](../tests/sqlite_checks.py) |
| Compiler and ABI support | The compiler supplies TLS relocations and atomic builtins. The library supplies the initial image, thread pointer, worker storage and [C thread adapters](../docs/abi.md#c-threads-and-atomics). The supported executable uses static TLS with fixed offsets. |
| Partial | Local passwd lookup, host and service databases, DNS, process-shared synchronization, scheduling, socket options and Linux device requests. See the rows below for follow-up packages. |
| Later work | [Package 706](../docs/testing.md#posix-ipc-and-scheduling) adds named semaphores and asynchronous I/O. The static SQLite build omits extensions. |

### Stage 7

[Package 701](../docs/abi.md#static-pie) adds `rcrt1.o` and `libc-pie.a` for static ELF64 PIE, including RELA, packed RELR, read-only protection after relocation and rebased static TLS. Both entry modes run preinit, init and fini arrays. [Three linkers](../docs/testing.md#static-pie) exercise the entry contract and the SQLite shell. No public C declarations changed.

[Package 702](../docs/abi.md#shared-startup) adds the interpreter `ld-npk.so.1`, `dcrt1.o` and `libnpkc.so.1`. The [three-linker tests](../docs/testing.md#shared-startup) cover transitive startup dependencies, initial-exec TLS, eager unversioned symbols, search paths, hard links and cycles. The executable keeps its lifecycle arrays.

[Package 703](../docs/abi.md#shared-binding-and-lifecycle) adds GNU version requirements and definitions, executable interposition, dynamic TLS and library callbacks for the startup graph. [Tests](../docs/testing.md#shared-binding-and-lifecycle) cover old and default versions, late access on workers, missing weak TLS, dependency cycles, normal and early exit, and malformed metadata. No new C header is needed.

[Package 704](../docs/abi.md#runtime-modules) adds [dlfcn.h](../include/dlfcn.h) and runtime loading of rebuilt ELF modules. Tests cover [per-thread errors and TLS, symbol scope, unload and reload](../docs/testing.md#runtime-modules), including Lua and SQLite C extensions. Both binding modes resolve eagerly. Late TLS uses general-dynamic or local-dynamic access. Initial-exec and TLSDESC remain limited to startup storage.

[Package 705](../docs/testing.md#unix-text-and-accounts) adds [local passwd and group enumeration](../docs/abi.md#local-account-lookup), [US locale data](../data/en_US.json), [iconv, regex and wordexp](../docs/abi.md#unix-text). [findtext](../examples/findtext.c) filters lines by a compiled expression and expands file lists. Command substitution is disabled. Locale-aware sorting, non-ASCII regex classes, additional encodings, shell parameter forms and the remaining extension profiles are tracked below.

[Package 706](../docs/testing.md#posix-ipc-and-scheduling) adds 37 entry points. Five manage [named semaphores and shared memory](../src/ipc.npk), ten implement [message queues](../include/mqueue.h), eight implement [asynchronous I/O](../include/aio.h) and fourteen cover [scheduler policy and affinity](../include/sched.h) for processes and threads. The [handoff example](../examples/handoff.c) combines shared memory, a queue and a named semaphore. See [limits and lifetimes](../docs/abi.md#posix-ipc-and-scheduling) and [timings](../research/findings.md#n38--posix-ipc).

[Package 707](../docs/testing.md#shell-and-build-utilities) closes Stage 7 with 60 public entry points and nine new headers (`alloca.h`, `paths.h`, `getopt.h`, `ftw.h`, `sys/times.h`, `sys/utsname.h`, `sys/statvfs.h`, `sys/file.h`, `sys/param.h`) covering byte/string helpers, signal waits and names, process waits and priority, PTY and terminal job control, filesystem statistics, locks, option parsing and directory tree walks. Untouched upstream `dash 0.5.12` builds and runs on npklibc across fixed static, static PIE and shared modes (GCC, Clang and `npkcee`/`npkld`) and drives both its own Autoconf `configure` script and `zlib`'s `configure --static` build inside a scratch sysroot. See the [classified gap inventory](../docs/abi.md#interface-gap-classification), [manifest](../examples/manifest.c) and [timings](../research/findings.md#n39--shell-utilities-and-compiler-library-attributes).

### Stage 8

[Package 801](../docs/testing.md#profile-inventory-and-feature-guards) publishes the machine-checked declaration-by-declaration ledger ([inventory.json](inventory.json) and [inventory.md](inventory.md)) covering 99 headers (80 present, 19 open), 1,889 declarations (1,759 tested, 130 open across packages 803 and 804) and all 1,158 exported ABI symbols (1,099 public, 59 private/startup). It normalizes every feature-test guard through [bits/features.h](../include/bits/features.h) so all headers pass `-Wundef -Werror`, eliminates strict ISO C17 leaks (`stddef.h`/`limits.h`/`stdarg.h`/`bits/pthread.h` transitive includes, `sigset_t`, `tm_gmtoff`/`tm_zone`), adds the C17 `setjmp` macro, closes the remaining four untested exports (`_setjmp`, `_longjmp`, `tcflow`, `tcsendbreak`), and verifies positive declarations and negative isolation across 14 profiles with GCC, Clang and `npkcee`. See [N40](../research/findings.md#n40--compiler-predefined-macros-and-header-ownership).

[Package 802](../docs/testing.md#c17-conformance-and-compiler-headers) completes ISO/IEC 9899:2018 (C17) hosted coverage with zero open C17 items across all 29 standard headers plus [stdc-predef.h](../include/stdc-predef.h). It adds [iso646.h](../include/iso646.h), [stdalign.h](../include/stdalign.h) (with C23 keyword transition), `L_tmpnam` and `tmpnam`, updates `aligned_alloc` to C17 DR 460, fixes SSE2 quiet-NaN `FE_INVALID` and signed-zero handling in `fmin*`/`fmax*`, hardens [tgmath.h](../include/tgmath.h) against `#undef complex`, names `enum memory_order` in [stdatomic.h](../include/stdatomic.h), verifies aggregate/complex/vector varargs in [stdarg.h](../include/stdarg.h), and reconciles compiler header ownership (`ours-then-cc` with compiler SIMD intrinsics and `--sysroot` `<stdc-predef.h>` pre-inclusion) across GCC, Clang and `npkcee`. See [N41](../research/findings.md#n41--c17-conformance-audit-and-compiler-header-reconciliation).

[Package 803](../docs/testing.md#c23-conformance-retention-and-negative-compile-checks) closes all 98 open ISO/IEC 9899:2024 (C23) declarations across 16 headers (leaving zero open C23 items in [inventory.md](inventory.md)), adding [stdbit.h](../include/stdbit.h) (all 70 addressable typed functions and 14 generic macros), [stdckdint.h](../include/stdckdint.h), `memset_explicit` with hosted `-O2` optimizer-retention verification, trapping `free_sized`/`free_aligned_sized` and `memalignment`, `strfrom{f,d,l}`, `fesetexcept`/`fetestexceptflag`, `TIME_{MONOTONIC,ACTIVE,THREAD_ACTIVE}` and `timespec_getres`, all 15 `__STDC_VERSION_*_H__` macros, all `<limits.h>`/`<stdint.h>` `*_WIDTH` macros, `<float.h>` `*_NORM_MAX`/`*_SNAN`, `nullptr_t`, `unreachable()`, `atomic_char8_t` (hiding `ATOMIC_VAR_INIT` in C23), `PRIb*`/`PRIB*`/`SCNb*`, C23 `%i` binary scanning, variadic `assert(...)` and all 11 QChar const-preserving generics with 56 negative compile checks. See [N42](../research/findings.md#n42--c23-delta-qchar-generics-and-optimizer-retention).

## Remaining work

| Area | First package | Remaining work and profiles |
| --- | --- | --- |
| Process startup, exit handlers, errno | 003, 006, 110, 204, 305, 405, 601, 602, 605, 701, 702, 703, 704 | 804 for POSIX startup and exit profile audit |
| string.h, strings.h, memory.h | 004, 005, 108, 305, 506, 609, 803 | C23 complete; 804 for additional collation data and extensions |
| ctype.h, locale.h, langinfo.h | 007, 506, 507, 605, 705 | 804 for additional profiles, linguistic collation and runtime locale data |
| stddef.h, stdint.h, limits.h, inttypes.h, assert.h, stdbool.h, stdlib.h | 101–110, 407, 409, 502, 507, 508, 803 | C17/C23 complete; 804 for POSIX/GNU extensions |
| float.h, stdarg.h, stdalign.h, stdnoreturn.h, iso646.h, stdatomic.h, stdbit.h, stdckdint.h | 301, 501, 604, 802, 803 | C17/C23 complete and compiler-reconciled |
| unistd.h, fcntl.h, sys/types.h, sys/stat.h, sys/mman.h, sys/uio.h | 006, 102, 201, 202, 401, 407, 408, 607, 609, 705, 706, 707 | 804 for remaining POSIX I/O, VM, metadata and process options |
| stdio.h | 203–207, 302–305, 407, 503, 508, 509, 605, 707, 803 | C23 complete; 804 for positional arguments and remaining POSIX options |
| dirent.h, libgen.h, glob.h, fnmatch.h, sys/wait.h, spawn.h, sys/resource.h, termios.h | 401–408, 707 | 804 for remaining Unix and BSD/GNU options |
| time.h, sys/time.h, utime.h, signal.h, setjmp.h | 403–406, 506, 605, 609, 706, 707, 803 | C23 complete; TZif rule tails and remaining POSIX variants in 804 |
| math.h, fenv.h, complex.h, tgmath.h | 501, 504, 505, 802, 803 | C17/C23 complete (optional `_Imaginary` omitted) |
| wchar.h, wctype.h, uchar.h | 507, 508, 705, 803 | C23 complete; 804 for further locale data |
| pthread.h, sched.h, threads.h, semaphore.h | 602–605, 706 | Priority protocols, shared mutexes and conditions and profile audit in 804 |
| sys/socket.h, sys/un.h, netinet/in.h, netinet/tcp.h, arpa/inet.h | 606, 607 | More options and protocols in 804 |
| poll.h, sys/poll.h, sys/select.h, sys/epoll.h | 606 | Additional Linux flags and profile audit in 804 |
| netdb.h | 608 | Database enumeration, reentrant extensions and protocol and network databases remain open |
| sys/ioctl.h | 609, 707 | Selected Linux descriptor, terminal and PTY requests. More device constants and Unix options in 804 |
| pwd.h, grp.h | 609, 705 | 804 for account backends, process-wide credential changes and extensions |
| dlfcn.h | 704 | 804 for remaining profiles, lookup extensions and deferred binding |
| iconv.h, regex.h, wordexp.h | 705 | 804 for more encodings, collating symbols, Unicode classes, capture ties and parameter operators |
| aio.h, mqueue.h | 706 | Optional prioritized I/O, notification resource failure and extension profiles in 804 |
| alloca.h, paths.h, getopt.h, ftw.h, sys/times.h, sys/utsname.h, sys/statvfs.h, sys/file.h, sys/param.h | 707 | 804 for BSD/GNU extensions (`optreset`, LFS64 aliases, `GLOB_ALTDIRFUNC`) and profile audit |
