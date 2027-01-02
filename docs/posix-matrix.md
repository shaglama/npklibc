# POSIX option groups, legacy aliases and real consumer matrix

This matrix records the Package 804 disposition for POSIX.1-2024 option groups, transitional LFS64 and legacy aliases, prioritized GNU/BSD extensions and real upstream consumers on Linux x86-64. Every exported symbol and feature-test macro guard is machine-checked in [roadmap/inventory.json](../roadmap/inventory.json) and verified across 14 caller profiles by [tests/profile_checks.py](../tests/profile_checks.py) and [tests/posix_options.c](../tests/posix_options.c).

## POSIX.1-2024 option groups

Every option macro in [unistd.h](../include/unistd.h) agrees numerically with `sysconf(_SC_*)` in [src/resources.npk](../src/resources.npk). Unsupported optional groups advertise `-1` in both `<unistd.h>` and `sysconf()` (leaving `errno` unchanged) rather than exposing silent stubs.

| Option group | `<unistd.h>` macro | `sysconf` key | Value | Status | Backing implementation |
| --- | --- | --- | ---: | --- | --- |
| Base POSIX.1-2024 | `_POSIX_VERSION` | `_SC_VERSION` | `202405L` | Supported | Core library + POSIX.1-2024 additions (`posix_close`, `posix_devctl`, `endian.h`, `libintl.h` with its `_l` functions, `getlocalename_l`, `ALTMON_*`/`ABALTMON_*`, `accept4`, `ppoll`, `pipe2`, `dup3`, `asprintf`, `strchrnul`, `ptsname_r`, `posix_spawn_file_actions_add[f]chdir`, `*_clocklock`/`*_clockwait`) |
| Shell & Utilities | `_POSIX2_VERSION`, `_POSIX_SHELL`, `_POSIX2_C_BIND` | `_SC_2_VERSION`, `_SC_SHELL`, `_SC_2_C_BIND` | `202405L` / `1` | Supported | [words.npk](../src/words.npk), [regex.npk](../src/regex.npk), [expand.npk](../src/expand.npk), [match.npk](../src/match.npk), verified with `dash 0.5.12` |
| Job Control & Saved IDs | `_POSIX_JOB_CONTROL`, `_POSIX_SAVED_IDS` | `_SC_JOB_CONTROL`, `_SC_SAVED_IDS` | `1` | Supported | [io.npk](../src/io.npk), [posix.npk](../src/posix.npk) |
| Regular Expressions | `_POSIX_REGEXP` | `_SC_REGEXP` | `1` | Supported | [regex.npk](../src/regex.npk) (BRE/ERE, UTF-8 byte offsets). Not implemented: the leftmost-longest rule for subexpressions (among matches of equal length the first alternative wins), `REG_MINIMAL` and the lazy modifiers (`REG_BADRPT`), equivalence classes and collating symbols. See [the reasons](abi.md#regular-expressions) |
| Threads & Thread-Safe Functions | `_POSIX_THREADS`, `_POSIX_THREAD_SAFE_FUNCTIONS` | `_SC_THREADS`, `_SC_THREAD_SAFE_FUNCTIONS` | `202405L` | Supported | [pthreads.npk](../src/pthreads.npk), [tls.npk](../src/tls.npk), reentrant `*_r` APIs |
| Thread Stack & Priority Attrs | `_POSIX_THREAD_ATTR_STACKADDR`, `_POSIX_THREAD_ATTR_STACKSIZE`, `_POSIX_THREAD_PRIORITY_SCHEDULING` | `_SC_THREAD_ATTR_STACKADDR`, `_SC_THREAD_ATTR_STACKSIZE`, `_SC_THREAD_PRIORITY_SCHEDULING` | `202405L` | Supported | [thread_attr.npk](../src/thread_attr.npk), [pthreads.npk](../src/pthreads.npk) |
| Barriers, RW Locks, Spin Locks, Timeouts | `_POSIX_BARRIERS`, `_POSIX_READER_WRITER_LOCKS`, `_POSIX_SPIN_LOCKS`, `_POSIX_TIMEOUTS` | `_SC_BARRIERS`, `_SC_READER_WRITER_LOCKS`, `_SC_SPIN_LOCKS`, `_SC_TIMEOUTS` | `202405L` | Supported | [thread_barrier.npk](../src/thread_barrier.npk), [thread_rw.npk](../src/thread_rw.npk), [thread_mutex.npk](../src/thread_mutex.npk), [thread_cond.npk](../src/thread_cond.npk) |
| Clock Selection & Monotonic Clock | `_POSIX_CLOCK_SELECTION`, `_POSIX_MONOTONIC_CLOCK` | `_SC_CLOCK_SELECTION`, `_SC_MONOTONIC_CLOCK` | `202405L` | Supported | [clocks.npk](../src/clocks.npk), [io.npk](../src/io.npk), [vdso.npk](../src/vdso.npk) |
| Realtime Signals | `_POSIX_REALTIME_SIGNALS` | `_SC_REALTIME_SIGNALS` | `202405L` | Supported | [signals.npk](../src/signals.npk) (`SIGRTMIN` 34 to `SIGRTMAX` 64, `SA_SIGINFO`, `sigwaitinfo`, `sigtimedwait`, `sigqueue`, `sig2str`, `str2sig`, `psiginfo`) |
| Priority Scheduling | `_POSIX_PRIORITY_SCHEDULING` | `_SC_PRIORITY_SCHEDULING` | `202405L` | Supported | [io.npk](../src/io.npk) (`sched_*`) |
| Memory Mapping, Locking & Protection | `_POSIX_MAPPED_FILES`, `_POSIX_MEMLOCK`, `_POSIX_MEMLOCK_RANGE`, `_POSIX_MEMORY_PROTECTION`, `_POSIX_FSYNC` | `_SC_MAPPED_FILES`, `_SC_MEMLOCK`, `_SC_MEMLOCK_RANGE`, `_SC_MEMORY_PROTECTION`, `_SC_FSYNC` | `202405L` | Supported | [io.npk](../src/io.npk) |
| Advisory Information | `_POSIX_ADVISORY_INFO` | `_SC_ADVISORY_INFO` | `202405L` | Supported | [posix.npk](../src/posix.npk) (`posix_fadvise`, `posix_fallocate`, `posix_madvise`) |
| Spawn | `_POSIX_SPAWN` | `_SC_SPAWN` | `202405L` | Supported | [spawn.npk](../src/spawn.npk) (including scheduling attributes and POSIX.1-2024 `addchdir`, `addfchdir` and `POSIX_SPAWN_SETSID`) |
| Message Passing, Semaphores, Shared Memory | `_POSIX_MESSAGE_PASSING`, `_POSIX_SEMAPHORES`, `_POSIX_SHARED_MEMORY_OBJECTS` | `_SC_MESSAGE_PASSING`, `_SC_SEMAPHORES`, `_SC_SHARED_MEMORY_OBJECTS` | `202405L` | Supported | [ipc.npk](../src/ipc.npk), [io.npk](../src/io.npk), [thread_sem.npk](../src/thread_sem.npk) |
| Asynchronous I/O | `_POSIX_ASYNCHRONOUS_IO` | `_SC_ASYNCHRONOUS_IO` | `202405L` | Supported | [async_io.npk](../src/async_io.npk) (256 slots, 64 descriptor queues) |
| IPv6 & Raw Sockets | `_POSIX_IPV6`, `_POSIX_RAW_SOCKETS` | `_SC_IPV6`, `_SC_RAW_SOCKETS` | `202405L` | Supported | [net.npk](../src/net.npk), [inet.npk](../src/inet.npk), [resolver.npk](../src/resolver.npk), [posix.npk](../src/posix.npk) (`<net/if.h>`) |
| X/Open System Interfaces (XSI) | `_XOPEN_VERSION`, `_XOPEN_UNIX` | `_SC_XOPEN_VERSION`, `_SC_XOPEN_UNIX` | `800` / `1` | Supported | SysV IPC (`sys/{ipc,msg,sem,shm}.h`), `<search.h>`, `<syslog.h>`, `<fmtmsg.h>`, `<monetary.h>`, `<nl_types.h>` with `NLSPATH`, `<utmpx.h>` (empty DB matching musl), `mknod`, `swab`, `<math.h>` constants, `signgam` and [Bessel functions](abi.md#bessel-functions-and-signgam). Not implemented: the `NLSPATH` search for `gettext` |
| Timers & CPU-Time Clocks | `_POSIX_TIMERS`, `_POSIX_CPUTIME`, `_POSIX_THREAD_CPUTIME` | `_SC_TIMERS`, `_SC_CPUTIME`, `_SC_THREAD_CPUTIME` | `202405L` | Supported | [timers.npk](../src/timers.npk) (`timer_create` with `SIGEV_SIGNAL`, `SIGEV_THREAD` and `SIGEV_NONE`), [clocks.npk](../src/clocks.npk) (`clock_getcpuclockid`, `pthread_getcpuclockid`, `clock_settime`) |
| Prioritized I/O | `_POSIX_PRIORITIZED_IO` | `_SC_PRIORITIZED_IO` | `-1` | Unsupported (`-1`) | `aio_reqprio == 0` only; `_SC_AIO_PRIO_DELTA_MAX == 0` |
| Typed Memory Objects | `_POSIX_TYPED_MEMORY_OBJECTS` | `_SC_TYPED_MEMORY_OBJECTS` | `-1` | Unsupported (`-1`) | Not applicable on standard Linux x86-64 (also `-1` in glibc and musl) |
| Mutex Priority Inheritance / Protection | `_POSIX_THREAD_PRIO_INHERIT`, `_POSIX_THREAD_PRIO_PROTECT` | `_SC_THREAD_PRIO_INHERIT`, `_SC_THREAD_PRIO_PROTECT` | `-1` | Unsupported (`-1`) | `pthread_mutexattr_setprotocol` rejects non-`PTHREAD_PRIO_NONE` with `ENOTSUP` |
| Process-Shared Mutex/Cond | `_POSIX_THREAD_PROCESS_SHARED` | `_SC_THREAD_PROCESS_SHARED` | `-1` | Unsupported (`-1`) | Process-shared rwlocks, barriers, spin locks and semaphores are supported; mutex/cond stay `PTHREAD_PROCESS_PRIVATE` (`ENOTSUP` for `PTHREAD_PROCESS_SHARED`) |
| Sporadic Server | `_POSIX_SPORADIC_SERVER`, `_POSIX_THREAD_SPORADIC_SERVER` | `_SC_SPORADIC_SERVER`, `_SC_THREAD_SPORADIC_SERVER` | `-1` | Unsupported (`-1`) | Linux has no such policy; `SCHED_SPORADIC` is absent |
| X/Open Realtime Groups | `_XOPEN_REALTIME`, `_XOPEN_REALTIME_THREADS` | `_SC_XOPEN_REALTIME`, `_SC_XOPEN_REALTIME_THREADS` | `-1` | Unsupported (`-1`) | They include prioritized I/O and mutex priority protocols |
| Close on fork | `O_CLOFORK`, `FD_CLOFORK`, `F_DUPFD_CLOFORK`, `SOCK_CLOFORK`, `MSG_CMSG_CLOFORK` | — | absent | Unsupported | Linux has no close-on-fork flag. The names stay undefined, so a program can test for them |
| XSI Encryption (`crypt`) | `_XOPEN_CRYPT` | `_SC_XOPEN_CRYPT` | `-1` | Unsupported (`-1`) | External `libxcrypt` on modern Linux (removed from glibc 2.39+); classified `unsupported` in [inventory.md](../roadmap/inventory.md#unsupported-optional-posix-option-groups) |
| XSI Legacy NDBM (`<ndbm.h>`) | — | — | absent | Unsupported | External `libgdbm-compat` on Linux; omitted by both glibc 2.43 and musl 1.2.5; classified `unsupported` in [inventory.md](../roadmap/inventory.md#unsupported-optional-posix-option-groups) |

## Withdrawn interfaces

npklibc targets POSIX.1-2024. Earlier issues of the standard had more interfaces. The common ones stay available to programs that ask for the older issue, or that use the default or GNU profile.

| Withdrawn in | Provided | Not provided |
| --- | --- | --- |
| POSIX.1-2001 | `getpagesize`, `wait3` | `brk`, `sbrk`, `chroot`, `cuserid`, `getdtablesize`, `getpass`, `getw`, `putw`, `gamma`, `sigstack`, `ttyslot`, `valloc`, `<regexp.h>`, `<varargs.h>` |
| POSIX.1-2008 | `bcmp`, `bcopy`, `bzero`, `index`, `rindex`, `usleep`, `ualarm`, `gethostbyname`, `gethostbyaddr`, `h_errno`, `vfork`, `wcswcs` | `bsd_signal`, `ecvt`, `fcvt`, `gcvt`, `ftime`, `getcontext`, `setcontext`, `makecontext`, `swapcontext`, `getwd`, `mktemp`, `pthread_attr_getstackaddr`, `pthread_attr_setstackaddr`, `scalb` |
| POSIX.1-2024 | `asctime_r`, `ctime_r`, `ftw`, `getitimer`, `setitimer`, `gettimeofday`, `isascii`, `toascii`, `rand_r`, `setpgrp`, `siginterrupt`, `utime`, `_setjmp`, `_longjmp` | `gets`, `tempnam`, `_tolower`, `_toupper`, `pthread_getconcurrency`, `pthread_setconcurrency`, `sighold`, `sigignore`, `sigpause`, `sigrelse`, `sigset`, `ulimit`, the trace option, and STREAMS (`<stropts.h>`) |

A missing name is an error when the program is compiled or linked. None of them has a stub. Each has a replacement in the current standard: `snprintf` for the `cvt` functions, `mkstemp` for `mktemp` and `tempnam`, `fgets` for `gets`, `sigaction` and `sigprocmask` for the signal functions, `pthread_attr_setstack` for `pthread_attr_setstackaddr`, `getrlimit` for `ulimit` and `getdtablesize`, and `scalbn` for `scalb`. Contexts have no replacement except threads. Linux never had STREAMS or the trace option.

## Transitional LFS64 and legacy aliases

Because Linux x86-64 LP64 already uses 64-bit `off_t`, `ino_t`, `blkcnt_t`, `rlim_t`, `fsblkcnt_t` and `fsfilcnt_t`, every transitional `*64` API is a zero-overhead ABI alias of its 64-bit base symbol and is isolated behind `#if __NPK_LFS64` (`_LARGEFILE64_SOURCE` or `_GNU_SOURCE`):

| Header | LFS64 symbols & types | Base target | Hidden in |
| --- | --- | --- | --- |
| [fcntl.h](../include/fcntl.h) | `open64`, `openat64`, `creat64`, `posix_fadvise64`, `posix_fallocate64` | `open`, `openat`, `creat`, `posix_fadvise`, `posix_fallocate` | `c17`, `c23`, `posix*`, `xopen*`, `default`, `bsd` |
| [sys/stat.h](../include/sys/stat.h) | `struct stat64`, `stat64`, `fstat64`, `lstat64`, `fstatat64` | `stat`, `fstat`, `lstat`, `fstatat` | `c17`, `c23`, `posix*`, `xopen*`, `default`, `bsd` |
| [unistd.h](../include/unistd.h) | `pread64`, `pwrite64`, `lseek64`, `truncate64`, `ftruncate64`, `lockf64` | `pread`, `pwrite`, `lseek`, `truncate`, `ftruncate`, `lockf` | `c17`, `c23`, `posix*`, `xopen*`, `default`, `bsd` |
| [sys/uio.h](../include/sys/uio.h) | `preadv64`, `pwritev64`, `preadv64v2`, `pwritev64v2` | `preadv`, `pwritev`, `preadv2`, `pwritev2` | `c17`, `c23`, `posix*`, `xopen*`, `default`, `bsd` |
| [dirent.h](../include/dirent.h) | `struct dirent64`, `readdir64`, `scandir64`, `alphasort64`, `versionsort64` (`__NPK_GNU`) | `readdir`, `scandir`, `alphasort`, `versionsort` | `c17`, `c23`, `posix*`, `xopen*`, `default`, `bsd` |
| [glob.h](../include/glob.h) | `glob64_t`, `glob64`, `globfree64` | `glob`, `globfree` | `c17`, `c23`, `posix*`, `xopen*`, `default`, `bsd` |
| [stdio.h](../include/stdio.h) | `fpos64_t`, `fopen64`, `freopen64`, `tmpfile64`, `fseeko64`, `ftello64`, `fgetpos64`, `fsetpos64` | `fopen`, `freopen`, `tmpfile`, `fseek`, `ftell`, `fgetpos`, `fsetpos` | `c17`, `c23`, `posix*`, `xopen*`, `default`, `bsd` |
| [sys/mman.h](../include/sys/mman.h) | `mmap64` | `mmap` | `c17`, `c23`, `posix*`, `xopen*`, `default`, `bsd` |
| [sys/resource.h](../include/sys/resource.h) | `rlim64_t`, `RLIM64_INFINITY`, `struct rlimit64`, `getrlimit64`, `setrlimit64`, `prlimit64` (`__NPK_GNU`) | `getrlimit`, `setrlimit`, `prlimit` | `c17`, `c23`, `posix*`, `xopen*`, `default`, `bsd` |
| [sys/statvfs.h](../include/sys/statvfs.h) | `struct statvfs64`, `statvfs64`, `fstatvfs64` | `statvfs`, `fstatvfs` | `c17`, `c23`, `posix*`, `xopen*`, `default`, `bsd` |
| [sys/types.h](../include/sys/types.h) | `off64_t` | `off_t` | `c17`, `c23`, `posix*`, `xopen*`, `default`, `bsd` |

Legacy non-LFS64 aliases and compatibility layers:

| Interface | Header | Feature guard | Notes |
| --- | --- | --- | --- |
| `vfork` | [unistd.h](../include/unistd.h) | `__NPK_DEFAULT \|\| __NPK_XOPEN(500)` | Safe alias of `fork` preserving split-stack, TLS and `pthread_atfork` invariants |
| `swab` | [unistd.h](../include/unistd.h) | `__NPK_DEFAULT \|\| __NPK_HAS_XOPEN` | XSI adjacent-byte swapper |
| `gethostbyname[2]`, `gethostbyaddr`, `h_errno`, `hstrerror` | [netdb.h](../include/netdb.h) | `__NPK_DEFAULT` | Thread-local host buffers |
| `gethostent`, `getserv*`, `getproto*`, `getnet*` and their `set*ent`/`end*ent` calls | [netdb.h](../include/netdb.h) | POSIX `<netdb.h>` | `/etc/hosts`, `/etc/services`, `/etc/protocols` (with core fallback) and `/etc/networks` |
| `inet_aton`, `inet_network`, `inet_makeaddr`, `inet_netof`, `inet_lnaof` | [arpa/inet.h](../include/arpa/inet.h) | `__NPK_DEFAULT` | Legacy classful IPv4 parsing/formatting |
| `timerisset`, `timerclear`, `timercmp`, `timeradd`, `timersub` | [sys/time.h](../include/sys/time.h) | `__NPK_DEFAULT` | BSD `struct timeval` arithmetic macros |
| `setutxent`, `endutxent`, `getutxent`, `getutxid`, `getutxline`, `pututxline` | [utmpx.h](../include/utmpx.h) | XSI `<utmpx.h>` | Empty accounting database matching musl 1.2.5 |

## Prioritized GNU and BSD additions

| Addition | Header | Feature guard | Semantics & consumer |
| --- | --- | --- | --- |
| `dladdr`, `dlinfo` (`RTLD_DI_LMID`, `RTLD_DI_LINKMAP`, `RTLD_DI_ORIGIN`) | [dlfcn.h](../include/dlfcn.h) | `__NPK_GNU` | Queries live ELF `PT_LOAD` and `DT_SYMTAB`/`DT_STRTAB` across main PIE and late `dlopen` modules; returns `0` / error cleanly in static binaries |
| `GLOB_NOMAGIC`, `GLOB_ALTDIRFUNC`, `GLOB_PERIOD`, `GLOB_MAGCHAR`, `GLOB_TILDE`, `GLOB_TILDE_CHECK`, `GLOB_ONLYDIR`, `glob_t.gl_flags` | [glob.h](../include/glob.h) | `__NPK_DEFAULT` | 72-byte glibc-compatible `glob_t` with C ABI callback trampoline for `gl_opendir`/`gl_readdir`/`gl_closedir`/`gl_lstat`/`gl_stat`; enables `dash --enable-glob` |
| `optreset` | [getopt.h](../include/getopt.h), [unistd.h](../include/unistd.h) | `__NPK_DEFAULT` | Resets `getopt` / `getopt_long` / `getopt_long_only` scan state on the next call |
| `posix_spawn_file_actions_addchdir`, `addfchdir` (`_np` aliases) | [spawn.h](../include/spawn.h) | `__NPK_GNU \|\| __NPK_POSIX(202405L) \|\| __NPK_XOPEN(800)` (`_np`: `__NPK_GNU`) | Runs `chdir`/`fchdir` inside the child before `exec`, in order with the other actions |
| `strverscmp`, `versionsort` / `versionsort64` | [string.h](../include/string.h), [dirent.h](../include/dirent.h) | `__NPK_GNU` (`versionsort64`: `__NPK_GNU && __NPK_LFS64`) | GNU natural version comparison matching glibc and musl |
| `ffsl`, `ffsll` | [strings.h](../include/strings.h) | `__NPK_DEFAULT \|\| __NPK_XOPEN(800)` | 64-bit find-first-set bit |
| `prlimit` / `prlimit64` | [sys/resource.h](../include/sys/resource.h) | `__NPK_GNU` | Direct Linux `prlimit64(2)` wrapper |
| `semtimedop` | [sys/sem.h](../include/sys/sem.h) | `__NPK_GNU` | Timed System V semaphore wait (cancellation point) |
| `tdestroy` | [search.h](../include/search.h) | `__NPK_GNU` | Iterative post-order tree destruction with optional key callback |
| `vsyslog`, `LOG_PERROR` | [syslog.h](../include/syslog.h) | `__NPK_DEFAULT` | `va_list` syslog entry and stderr mirroring without priority and time |
| `F_OFD_GETLK`, `F_OFD_SETLK`, `F_OFD_SETLKW` | [fcntl.h](../include/fcntl.h) | `__NPK_GNU \|\| __NPK_POSIX(202405L) \|\| __NPK_XOPEN(800)` | Open file description locks |

## Real consumer support matrix

| Consumer | Key POSIX / GNU / BSD / LFS64 interfaces exercised | Build & verification status |
| --- | --- | --- |
| `dash 0.5.12` (default & `--enable-glob`) | `stat64`, `fstat64`, `lstat64`, `open64`, `readdir64`, `glob64`, `glob64_t`, `GLOB_NOMAGIC`, `glob_t.gl_flags`, `sigaction`, `sigprocmask`, `wait3`/`waitpid`, `getrlimit`, `fnmatch`, `sysconf`, `getopt`, `mempcpy`, `stpcpy`, `strchrnul`, `strsignal` | Self-hosted `configure` detects `stat64`, `glob64` and `open64` as `yes` (down to 6 non-Linux/withdrawn `no` lines: `gawk`, cross-compile, `minix/config.h` ×3, withdrawn `sigsetmask`); both default and `--enable-glob` builds (linking native `glob64`/`globfree64`) pass the POSIX shell corpus byte-for-byte against glibc/musl (note: upstream `dash` gates its `GLOB_ALTDIRFUNC` wrapper behind `#ifdef __GLIBC__`, while `tests/posix_options.c` tests npklibc's `GLOB_ALTDIRFUNC` callbacks directly) |
| `zlib 1.3.1` | `off64_t`, `fseeko`, `ftello`, `open`/`read`/`write`, `strerror`, `vsnprintf`, compiler SIMD headers under `ours-then-cc` | Configured and built by npklibc `dash` in scratch sysroot (`libz.a` + `minigzip`) |
| `SQLite 3.50.4` (static + shared extension) | `pread`/`pwrite`, `fcntl` locks, `mmap`/`mremap`, `fdatasync`, `utimes`, `getpwuid`, `pthread_*`, `dlopen`/`dlsym`/`dlclose` | Static, static PIE, shared `libsqlite3.so` and loadable C extension pass all transaction, recovery and WAL tests |
| `Lua 5.4.7` (static + dynamic C module) | Full C17 + `popen`/`pclose`, `mkstemp`, `dlopen`/`dlsym`, `flockfile`/`*_unlocked`, `localeconv`/`setlocale` | Portable `all.lua` + internal `ltests.c` + dynamic C extension reload pass |
| `chibicc`, `xxHash`, `QOI` | `glob`, `nftw`/`ftw`, `scandir`, `getopt_long`, `posix_spawn`, `realpath`, `mmap`, `open_memstream` | Built and compared byte-for-byte with glibc and musl across GCC, Clang and `npkcee` |
| GNU `make` (surveyed requirements) | `gettext`/`dgettext`/`textdomain`/`bindtextdomain`, `posix_spawn` + `addchdir`, `faccessat(..., AT_EACCESS)`, `strsignal`, `getrlimit`, `sigaction`, `stat64`/`readdir64`, `glob`/`fnmatch` | Core gettext/libintl, LFS64, spawn-chdir and POSIX shell interfaces now present; only optional Linux-specific `getloadavg` and withdrawn `sys_siglist` remain outside scope |
