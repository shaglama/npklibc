# Library coverage

Count a function only when its declaration, definition and observable behavior are checked. The table groups the initial surface by package. Package 801 expands this into a declaration-by-declaration ledger. A header appearing here never implies it is complete.

| Area | First package | Remaining work and profiles |
| --- | --- | --- |
| Process startup, immediate exit, errno | 003, 006 | 101, 110, 405, 601, 701 for hosted termination, full errno, signals, TLS and PIE |
| string.h, strings.h | 004, 005 | 108, 305, 506, 803, 804 for dynamic copies, tokenization, errors, collation and extensions |
| ctype.h, locale.h | 007 | 506, 507 for other locales and wide characters |
| stddef.h, stdint.h, limits.h, inttypes.h, assert.h, stdlib.h | 101–110 | 502, 803 for floating conversion and C23 changes |
| float.h, stdarg.h, stdbool.h, stdalign.h, stdnoreturn.h, iso646.h, stdatomic.h | 101 | Check compiler ownership, 301, 501, 604 and 802 |
| unistd.h, fcntl.h, sys/types.h, sys/stat.h, sys/mman.h | 006 | 102, 201, 202, 401, 407, 408 for POSIX I/O, VM, metadata and processes |
| stdio.h | 203–207 | 301–305, 503, 508, 605 for formatting, scanning, wide and locked streams |
| dirent.h, glob.h, fnmatch.h, sys/wait.h, spawn.h, termios.h | 401–408 | 705, 707 and 804 for Unix options |
| time.h, signal.h, setjmp.h | 403–406 | Thread behavior and POSIX variants in 601–605, 804 |
| math.h, fenv.h, complex.h, tgmath.h | 501–505 | Per-function error tables and C23 delta in 803 |
| wchar.h, wctype.h, uchar.h | 507, 508 | Locale data, conversion variants and feature macros in 705, 803 |
| pthread.h, threads.h, semaphore.h | 602–605 | Cancellation, interop, process-sharing and optional groups in 804 |
| sys/socket.h, netdb.h, arpa/inet.h, poll.h, sys/select.h | 606–608 | Socket options, protocols and Linux-specific APIs in 804 |
| dlfcn.h, pwd.h, grp.h, iconv.h, regex.h, aio.h, mqueue.h | 704–706 | POSIX and GNU matrix in 804 |
| stdbit.h, stdckdint.h | 803 | Compiler coordination and C23 conformance |
