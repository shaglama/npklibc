# Library coverage

Count a function only when its declaration, definition and observable behavior are checked. The table groups the initial surface by package. Package 801 expands this into a declaration-by-declaration ledger. A header appearing here never implies it is complete.

## Current scope

Stages 0 through 3 cover the static, single-threaded Linux x86-64 target. The [export check](../tests/run.py) lists the exact symbols, including private ABI support. [Runtime notes](../docs/abi.md) describe storage, error handling and exit policies. The C17 areas exercised include 7.2, 7.4, 7.8, 7.16, 7.18–7.22 and 7.24. All remain subject to a full profile audit.

| Caller profile | What the headers expose |
| --- | --- |
| Strict C17 | Standard names from the available headers. Integer conversion uses the traditional prefixes. Includes compiler-backed `stdarg.h`, byte and integer formatting and scanning, `strerror` and `perror`. LP64 fast integer typedefs use the same widths as the exact types. |
| C2x and C23 | Binary prefixes on integer conversion in base 0 or 2. C23 also declares `strdup` and `strndup`. Full C23 qualifiers, types and macros remain open. |
| `_POSIX_C_SOURCE=200809L` | Adds `setenv`, `unsetenv`, `posix_memalign`, `strtok_r`, `strnlen`, `strdup`, `strndup`, `SSIZE_MAX`, `mkstemp`, `mkdtemp`, `fdopen`, `fileno`, `fseeko`, `ftello`, `renameat`, `getline`, `getdelim`, `fmemopen`, `open_memstream`, `dprintf`, `vdprintf` and the integer-returning `strerror_r`. |
| `_GNU_SOURCE` | Also exposes `putenv`, `clearenv`, `getpagesize`, `mkostemp`, `pipe2`, `dup3`, pipe sizing commands, anonymous mapping flags, `asprintf`, `vasprintf` and the pointer-returning `strerror_r`. Other profiles have only partial support. |

Define feature macros before any include. The compiler supplies fundamental type macros and `__builtin_offsetof`. The library supplies the headers. Neither a complete hosted profile nor a drop-in replacement for a system sysroot is available yet.

The [file control header](../include/fcntl.h) covers opening, access and status flags, descriptor duplication, advisory record locks and pipe sizing. The [stat header](../include/sys/stat.h) follows the Linux x86-64 kernel layout. [stdio](../include/stdio.h) is byte-oriented. These streams have one byte of pushback and no wide conversion state or synchronization. The [stream contract](../docs/abi.md#files-and-streams) describes supported modes, buffering and ownership.

[Formatted I/O](../docs/abi.md#formatted-io) covers sequential arguments and byte strings. Conversion support is partial. The Linux error table covers 0 through 133 except unassigned 41 and 58. Unknown numbers use a decimal fallback. The `strerror` scratch area remains process-wide. The raw `va_list` reader supports general-purpose slots, double slots and long double stack alignment. Aggregate and vector varargs remain open.

## Remaining work

| Area | First package | Remaining work and profiles |
| --- | --- | --- |
| Process startup, exit handlers, errno | 003, 006, 110, 204, 305 | 405, 601, 701 for signals, TLS and PIE |
| string.h, strings.h | 004, 005, 108, 305 | 506, 803, 804 for collation and extensions |
| ctype.h, locale.h | 007 | 506, 507 for other locales and wide characters |
| stddef.h, stdint.h, limits.h, inttypes.h, assert.h, stdbool.h, stdlib.h | 101–110 | 407, 502, 507, 803 for system, floating and multibyte conversion and C23 changes |
| float.h, stdarg.h, stdalign.h, stdnoreturn.h, iso646.h, stdatomic.h | 301, 501, 604, 802 | Check compiler ownership and implement remaining macros |
| unistd.h, fcntl.h, sys/types.h, sys/stat.h, sys/mman.h | 006, 102, 201, 202 | 401, 407, 408 for POSIX I/O, VM, metadata and processes |
| stdio.h | 203–207, 302–305 | 503, 508, 605, 803, 804 for floating, wide and locked streams, C23 and positional arguments |
| dirent.h, glob.h, fnmatch.h, sys/wait.h, spawn.h, termios.h | 401–408 | 705, 707 and 804 for Unix options |
| time.h, signal.h, setjmp.h | 403–406 | Thread behavior and POSIX variants in 601–605, 804 |
| math.h, fenv.h, complex.h, tgmath.h | 501–505 | Per-function error tables and C23 delta in 803 |
| wchar.h, wctype.h, uchar.h | 507, 508 | Locale data, conversion variants and feature macros in 705, 803 |
| pthread.h, threads.h, semaphore.h | 602–605 | Cancellation, interop, process-sharing and optional groups in 804 |
| sys/socket.h, netdb.h, arpa/inet.h, poll.h, sys/select.h | 606–608 | Socket options, protocols and Linux-specific APIs in 804 |
| dlfcn.h, pwd.h, grp.h, iconv.h, regex.h, aio.h, mqueue.h | 704–706 | POSIX and GNU matrix in 804 |
| stdbit.h, stdckdint.h | 803 | Compiler coordination and C23 conformance |
