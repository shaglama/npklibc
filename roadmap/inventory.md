# Profile and declaration inventory

Generated from [inventory.json](inventory.json) by `scripts/inventory.py`. Every required header, macro, type, tag, enum constant, function and object has either a verified test entry, an explicit unsupported optional-group record, or an open row pointing to an active Stage 8 package. See also the [POSIX option-group, alias and consumer support matrix](../docs/posix-matrix.md).

## Summary

| Metric | Count |
| --- | ---: |
| Inventoried headers (present / unsupported / open) | 99 (98 / 1 / 0) |
| Inventoried declarations (tested / unsupported / open) | 4018 (3989 / 29 / 0) |
| Feature-guarded declarations with isolation checks | 581 |
| Exported ABI symbols accounted for (public / private+startup) | 1487 (1399 / 88) |
| Open items assigned to package 802 (C17 gaps) | 0 |
| Open items assigned to package 803 (C23 delta) | 0 |
| Open items assigned to package 804 (POSIX/GNU/BSD gaps) | 0 |

## Caller profiles

| Profile | Compiler flags | Scope |
| --- | --- | --- |
| `c17` | `-std=c17` | Strict ISO/IEC 9899:2018 with no feature-test macros |
| `c23` | `-std=c23` | ISO/IEC 9899:2024 with no POSIX or GNU feature-test macros |
| `posix1995` | `-std=c17 -D_POSIX_C_SOURCE=199506L` | POSIX.1c-1995 (threads and reentrant interfaces) |
| `posix2001` | `-std=c17 -D_POSIX_C_SOURCE=200112L` | POSIX.1-2001 (Issue 6 base) |
| `posix2008` | `-std=c17 -D_POSIX_C_SOURCE=200809L` | POSIX.1-2008 (Issue 7 base) |
| `posix2024` | `-std=c17 -D_POSIX_C_SOURCE=202405L` | POSIX.1-2024 (Issue 8 base) |
| `xopen500` | `-std=c17 -D_XOPEN_SOURCE=500` | Single UNIX Specification v2 (XSI 500) |
| `xopen600` | `-std=c17 -D_XOPEN_SOURCE=600` | Single UNIX Specification v3 (XSI 600) |
| `xopen700` | `-std=c17 -D_XOPEN_SOURCE=700` | Single UNIX Specification v4 (XSI 700) |
| `xopen800` | `-std=c17 -D_XOPEN_SOURCE=800` | POSIX.1-2024 XSI option (Issue 8 XSI 800) |
| `default` | `-std=c17 -D_DEFAULT_SOURCE` | Default BSD and System V compatibility extensions |
| `bsd` | `-std=c17 -D_BSD_SOURCE` | Legacy BSD extension selector |
| `lfs64` | `-std=c17 -D_LARGEFILE64_SOURCE` | Explicit 64-bit file offset aliases (LP64 equivalents) |
| `gnu` | `-std=c17 -D_GNU_SOURCE` | All POSIX, XSI, BSD, LFS64, Linux and GNU extensions |

## Compiler-header ownership reconciliation (packages 802-803)

npklibc owns all 29 ISO C17 headers plus `<stdc-predef.h>` and the C23 headers `<stdbit.h>` and `<stdckdint.h>`. Callers using `-nostdinc -Iinclude` get npklibc's headers exclusively; callers needing compiler target intrinsic headers (such as `<emmintrin.h>` or `<tmmintrin.h>`) place `-isystem include` ahead of the compiler resource directory so dynamic `FLT_ROUNDS`, addressable `<stdatomic.h>` and `<stdbit.h>` functions, POSIX `<limits.h>` constants and strict C17/C23 hygiene stay uniform across `npkcee`, GCC and Clang.

| Header | Standard | Status | Target package | Notes |
| --- | --- | --- | --- | --- |
| `complex.h` | C17 | verified | - | All 66 C17 complex functions and CMPLX macros; optional imaginary omitted (reconciled in 802) |
| `float.h` | C17 | verified | - | All 40 C17 macros (dynamic FLT_ROUNDS) plus C23 *_NORM_MAX, *_SNAN and __STDC_VERSION_FLOAT_H__ |
| `iso646.h` | C17 | verified | - | All 11 C17 7.9 alternative operator macros reconciled across npkcee/GCC/Clang |
| `limits.h` | C17 | verified | - | All 19 C17 limits, C23 *_WIDTH macros and guarded POSIX limits |
| `stdalign.h` | C17 | verified | - | C17 7.15 alignas/alignof macros with C23 keyword transition reconciled across npkcee/GCC/Clang |
| `stdarg.h` | C17 | verified | - | C17/C23 va_list and va_* macros; aggregate, complex and vector varargs verified in 802 |
| `stdatomic.h` | C17 | verified | - | All C17 lock-free macros, 37 atomic types, 6 functions and generic ops plus C23 atomic_char8_t (ATOMIC_VAR_INIT hidden in C23) |
| `stdbit.h` | C23 | verified | - | C23 7.18 bit and byte utilities (all 70 typed functions, 14 generic macros and endianness macros) |
| `stdbool.h` | C17 | verified | - | C17 bool/true/false and C23 keyword transition reconciled across npkcee/GCC/Clang in 802 |
| `stdckdint.h` | C23 | verified | - | C23 7.20 checked integer arithmetic macros (ckd_add, ckd_sub, ckd_mul) |
| `stddef.h` | C17 | verified | - | All C17 types/macros plus C23 nullptr_t, unreachable and __STDC_VERSION_STDDEF_H__ |
| `stdint.h` | C17 | verified | - | All 30 C17 types, 61 limit/constant macros and all C23 *_WIDTH macros |
| `stdnoreturn.h` | C17 | verified | - | C17 7.23 noreturn macro reconciled across npkcee/GCC/Clang in 802 |
| `tgmath.h` | C17 | verified | - | All 60 C17/C23 type-generic macros reconciled (#undef complex safe) |

## Header inventory

| Header | Standard | Owner | Status | Tested decls | Unsupported | Open decls | Open row | Notes |
| --- | --- | --- | --- | ---: | ---: | ---: | --- | --- |
| `aio.h` | POSIX | npklibc | verified | 26 | 0 | 0 | - | All 8 POSIX AIO functions and LFS64 macros; _POSIX_PRIORITIZED_IO advertised -1 |
| `alloca.h` | BSD/GNU | npklibc | verified | 1 | 0 | 0 | - | Stack allocation builtin macro alloca |
| `arpa/inet.h` | POSIX | npklibc | verified | 10 | 0 | 0 | - | hton*/ntoh* via netinet/in.h, inet_pton/ntop/addr/ntoa and guarded BSD helpers |
| `assert.h` | C17 | npklibc | verified | 2 | 0 | 0 | - | C17 7.2 complete; C23 static_assert keyword transition guarded |
| `complex.h` | C17 | shared-compiler | verified | 72 | 0 | 0 | - | All 66 C17 complex functions and CMPLX macros; optional imaginary omitted (reconciled in 802) |
| `cpio.h` | POSIX | npklibc | verified | 21 | 0 | 0 | - | POSIX cpio archive format mode and MAGIC constants |
| `ctype.h` | C17 | npklibc | verified | 30 | 0 | 0 | - | All 14 C17 functions plus POSIX.1-2008 *_l variants |
| `devctl.h` | POSIX | npklibc | verified | 1 | 0 | 0 | - | POSIX.1-2024 posix_devctl interface |
| `dirent.h` | POSIX | npklibc | verified | 33 | 0 | 0 | - | Directory streams, dirfd, scandir/alphasort, GNU versionsort and LFS64 aliases |
| `dlfcn.h` | POSIX | npklibc | verified | 20 | 0 | 0 | - | dlopen/dlsym/dlclose/dlerror, RTLD_* guards and GNU dladdr/dlinfo extensions |
| `endian.h` | POSIX | npklibc | verified | 16 | 0 | 0 | - | POSIX.1-2024 byte-order constants, macros and addressable htobe*/be*toh/htole*/le*toh functions |
| `errno.h` | C17 | npklibc | verified | 137 | 0 | 0 | - | EDOM, EILSEQ, ERANGE, per-thread errno and Linux x86-64 codes |
| `fcntl.h` | POSIX | npklibc | verified | 73 | 3 | 0 | - | open/openat/creat/fcntl/posix_fadvise/posix_fallocate, POSIX.1-2024 F_OFD_* and LFS64 aliases |
| `fenv.h` | C17 | npklibc | verified | 27 | 0 | 0 | - | All 11 C17 functions plus C23 fesetexcept, fetestexceptflag and __STDC_VERSION_FENV_H__ |
| `float.h` | C17 | shared-compiler | verified | 47 | 0 | 0 | - | All 40 C17 macros (dynamic FLT_ROUNDS) plus C23 *_NORM_MAX, *_SNAN and __STDC_VERSION_FLOAT_H__ |
| `fmtmsg.h` | XSI | npklibc | verified | 26 | 0 | 0 | - | XSI formatted diagnostic message facility honoring MSGVERB for the standard error |
| `fnmatch.h` | POSIX | npklibc | verified | 8 | 0 | 0 | - | fnmatch and POSIX flags |
| `ftw.h` | POSIX | npklibc | verified | 15 | 0 | 0 | - | ftw and nftw with FTW_PHYS/MOUNT/CHDIR/DEPTH and bounded descriptor eviction |
| `getopt.h` | BSD/GNU | npklibc | verified | 7 | 0 | 0 | - | getopt_long and getopt_long_only with permutation and BSD optreset |
| `glob.h` | POSIX | npklibc | verified | 23 | 0 | 0 | - | POSIX glob/globfree plus BSD GLOB_NOMAGIC/GLOB_ALTDIRFUNC/GLOB_TILDE/GLOB_PERIOD/GLOB_ONLYDIR and LFS64 glob64 |
| `grp.h` | POSIX | npklibc | verified | 15 | 0 | 0 | - | Local /etc/group lookup, enumeration and guarded BSD/GNU helpers (local file backend; NSS out of scope) |
| `iconv.h` | POSIX | npklibc | verified | 4 | 0 | 0 | - | iconv_open/iconv/iconv_close for ASCII, UTF-8/16/32 and 7 single-byte charsets |
| `inttypes.h` | C17 | npklibc | verified | 203 | 0 | 0 | - | All C17 types, functions and 154 PRI/SCN macros plus all C23 PRIb/PRIB/SCNb binary macros |
| `iso646.h` | C17 | shared-compiler | verified | 11 | 0 | 0 | - | All 11 C17 7.9 alternative operator macros reconciled across npkcee/GCC/Clang |
| `langinfo.h` | POSIX | npklibc | verified | 85 | 0 | 0 | - | nl_langinfo and nl_langinfo_l across C, C.UTF-8 and en_US.UTF-8, with the POSIX.1-2024 alternative month names |
| `libgen.h` | POSIX | npklibc | verified | 2 | 0 | 0 | - | basename and dirname |
| `libintl.h` | POSIX | npklibc | verified | 16 | 0 | 0 | - | POSIX.1-2024 message translation (gettext family with _l variants, textdomain, bindtextdomain, bind_textdomain_codeset) from GNU .mo files, with Plural-Forms, LANGUAGE and codeset conversion |
| `limits.h` | C17 | shared-compiler | verified | 140 | 0 | 0 | - | All 19 C17 limits, C23 *_WIDTH macros and guarded POSIX limits |
| `locale.h` | C17 | npklibc | verified | 25 | 0 | 0 | - | All C17 and POSIX.1-2024 locale_t APIs; built-in C, C.UTF-8 and en_US.UTF-8 profiles; any other name selects message catalogs through LC_MESSAGES |
| `math.h` | C17 | npklibc | verified | 247 | 0 | 0 | - | All 171 C17 real functions, classification macros, XSI Bessel functions, signgam and M_* constants, and C23 __STDC_VERSION_MATH_H__. The functions C23 adds are not provided |
| `memory.h` | BSD/GNU | npklibc | verified | 0 | 0 | 0 | - | Compatibility alias forwarding to string.h |
| `monetary.h` | POSIX | npklibc | verified | 2 | 0 | 0 | - | POSIX monetary formatting (strfmon and strfmon_l) |
| `mqueue.h` | POSIX | npklibc | verified | 12 | 0 | 0 | - | All 10 POSIX message queue functions with priority and SIGEV_THREAD notifications |
| `ndbm.h` | XSI | npklibc | unsupported | 0 | 9 | 0 | - | Explicitly unsupported optional XSI legacy key-value database (see docs/posix-matrix.md) |
| `net/if.h` | POSIX | npklibc | verified | 41 | 0 | 0 | - | POSIX network interface index/name lookup (if_nametoindex, if_indextoname, if_nameindex, if_freenameindex), Linux struct ifreq and IFF_* |
| `netdb.h` | POSIX | npklibc | verified | 65 | 0 | 0 | - | getaddrinfo/getnameinfo/freeaddrinfo/gai_strerror plus host, service, protocol and network databases with enumeration |
| `netinet/in.h` | POSIX | npklibc | verified | 63 | 0 | 0 | - | IPv4/IPv6 addresses, byte order, IN6_IS_ADDR_* and core socket options |
| `netinet/tcp.h` | POSIX | npklibc | verified | 12 | 0 | 0 | - | TCP_NODELAY and core Linux TCP socket options |
| `nl_types.h` | POSIX | npklibc | verified | 6 | 0 | 0 | - | POSIX message catalog interfaces (catopen with NLSPATH, catgets, catclose) with binary catalog parser |
| `paths.h` | BSD/GNU | npklibc | verified | 0 | 0 | 0 | - | Standard path macros (_PATH_BSHELL, _PATH_DEVNULL, _PATH_TTY, _PATH_TMP, etc.) |
| `poll.h` | POSIX | npklibc | verified | 15 | 0 | 0 | - | poll, POSIX.1-2024 ppoll and GNU POLLRDHUP |
| `pthread.h` | POSIX | npklibc | verified | 131 | 4 | 0 | - | Lifecycle, mutex/cond/rwlock/barrier/spin, cancellation, keys, sched; _POSIX_THREAD_PROCESS_SHARED/PRIO_* advertised -1 |
| `pwd.h` | POSIX | npklibc | verified | 12 | 0 | 0 | - | Local /etc/passwd lookup, enumeration and guarded GNU helpers (local file backend; NSS out of scope) |
| `regex.h` | POSIX | npklibc | verified | 28 | 0 | 0 | - | BRE/ERE regcomp/regexec/regerror/regfree with UTF-8 byte offsets and BSD REG_STARTEND; no lazy repetition or REG_MINIMAL, and equal-length ties prefer the first alternative |
| `sched.h` | POSIX | npklibc | verified | 38 | 1 | 0 | - | POSIX scheduling policy/priority/RR interval and guarded GNU CPU_SET/affinity |
| `search.h` | XSI | npklibc | verified | 23 | 0 | 0 | - | XSI queues (insque/remque), linear search (lfind/lsearch), hash tables (hcreate/hdestroy/hsearch) and AVL binary trees (tsearch/tfind/tdelete/twalk/GNU tdestroy) |
| `semaphore.h` | POSIX | npklibc | verified | 13 | 0 | 0 | - | Unnamed and named POSIX semaphores including POSIX.1-2024 sem_clockwait |
| `setjmp.h` | C17 | npklibc | verified | 8 | 0 | 0 | - | C17 setjmp macro and longjmp plus guarded POSIX sigsetjmp/_setjmp |
| `signal.h` | C17 | npklibc | verified | 162 | 0 | 0 | - | All C17 signal APIs plus POSIX actions/waits/killpg and realtime sigqueue |
| `spawn.h` | POSIX | npklibc | verified | 35 | 0 | 0 | - | posix_spawn/spawnp, file actions, attributes and POSIX.1-2024/GNU addchdir/addfchdir actions |
| `stdalign.h` | C17 | shared-compiler | verified | 4 | 0 | 0 | - | C17 7.15 alignas/alignof macros with C23 keyword transition reconciled across npkcee/GCC/Clang |
| `stdarg.h` | C17 | shared-compiler | verified | 6 | 0 | 0 | - | C17/C23 va_list and va_* macros; aggregate, complex and vector varargs verified in 802 |
| `stdatomic.h` | C17 | shared-compiler | verified | 90 | 0 | 0 | - | All C17 lock-free macros, 37 atomic types, 6 functions and generic ops plus C23 atomic_char8_t (ATOMIC_VAR_INIT hidden in C23) |
| `stdbit.h` | C23 | shared-compiler | verified | 88 | 0 | 0 | - | C23 7.18 bit and byte utilities (all 70 typed functions, 14 generic macros and endianness macros) |
| `stdbool.h` | C17 | shared-compiler | verified | 4 | 0 | 0 | - | C17 bool/true/false and C23 keyword transition reconciled across npkcee/GCC/Clang in 802 |
| `stdc-predef.h` | Predef | npklibc | verified | 0 | 0 | 0 | - | Hosted compiler pre-include (__STDC_ISO_10646__, __STDC_IEC_559__, __STDC_UTF_16__, __STDC_UTF_32__) |
| `stdckdint.h` | C23 | shared-compiler | verified | 4 | 0 | 0 | - | C23 7.20 checked integer arithmetic macros (ckd_add, ckd_sub, ckd_mul) |
| `stddef.h` | C17 | shared-compiler | verified | 9 | 0 | 0 | - | All C17 types/macros plus C23 nullptr_t, unreachable and __STDC_VERSION_STDDEF_H__ |
| `stdint.h` | C17 | shared-compiler | verified | 123 | 0 | 0 | - | All 30 C17 types, 61 limit/constant macros and all C23 *_WIDTH macros |
| `stdio.h` | C17 | npklibc | verified | 98 | 0 | 0 | - | All 45 C17 functions (including L_tmpnam/tmpnam), C23 %b/%B and %i binary scanning, plus POSIX/GNU extensions |
| `stdlib.h` | C17 | npklibc | verified | 119 | 1 | 0 | - | All 39 C17 functions, C23 free_sized/free_aligned_sized/memalignment/strfrom*/QChar bsearch, plus POSIX/XSI/GNU |
| `stdnoreturn.h` | C17 | shared-compiler | verified | 1 | 0 | 0 | - | C17 7.23 noreturn macro reconciled across npkcee/GCC/Clang in 802 |
| `string.h` | C17 | npklibc | verified | 45 | 0 | 0 | - | All 22 C17 functions, C23 memset_explicit and QChar qualifiers, plus POSIX/GNU helpers |
| `strings.h` | POSIX | npklibc | verified | 12 | 0 | 0 | - | strcasecmp/strncasecmp/*_l, guarded ffs and GNU ffsl/ffsll |
| `sys/epoll.h` | Linux | npklibc | verified | 27 | 0 | 0 | - | Linux epoll_create/create1/ctl/wait/pwait/pwait2 and packed epoll_event |
| `sys/file.h` | BSD/GNU | npklibc | verified | 8 | 0 | 0 | - | BSD advisory file locking (flock and LOCK_* constants) |
| `sys/ioctl.h` | Linux | npklibc | verified | 18 | 0 | 0 | - | ioctl and Linux descriptor, terminal, PTY and socket/interface requests (SIOCATMARK, SIOCGIFNAME, SIOCGIFINDEX) |
| `sys/ipc.h` | XSI | npklibc | verified | 9 | 0 | 0 | - | XSI System V IPC key generator (ftok), permission struct and control constants |
| `sys/mman.h` | POSIX | npklibc | verified | 42 | 7 | 0 | - | mmap/mmap64/mprotect/munmap/msync/mlock*/posix_madvise/shm_* and guarded madvise/mremap; _POSIX_TYPED_MEMORY_OBJECTS -1 |
| `sys/msg.h` | XSI | npklibc | verified | 8 | 0 | 0 | - | XSI System V message queues (msgget, msgsnd, msgrcv, msgctl) |
| `sys/param.h` | BSD/GNU | npklibc | verified | 20 | 0 | 0 | - | BSD MIN/MAX/howmany/roundup/bit-set helpers and MAXPATHLEN |
| `sys/poll.h` | BSD/GNU | npklibc | verified | 0 | 0 | 0 | - | Compatibility alias forwarding to poll.h |
| `sys/resource.h` | POSIX | npklibc | verified | 40 | 0 | 0 | - | getrlimit/setrlimit/getrusage/getpriority/setpriority, GNU prlimit and LFS64 aliases |
| `sys/select.h` | POSIX | npklibc | verified | 8 | 0 | 0 | - | select, pselect, fd_set and FD_* operations |
| `sys/sem.h` | XSI | npklibc | verified | 14 | 0 | 0 | - | XSI System V semaphore sets (semget, semop, semctl and GNU semtimedop) |
| `sys/shm.h` | XSI | npklibc | verified | 10 | 0 | 0 | - | XSI System V shared memory segments (shmget, shmat, shmdt, shmctl) |
| `sys/socket.h` | POSIX | npklibc | verified | 107 | 2 | 0 | - | Core sockets, sendmsg/recvmsg, CMSG_*, POSIX.1-2024 accept4, GNU sendmmsg/recvmmsg and sockatmark |
| `sys/stat.h` | POSIX | npklibc | verified | 61 | 0 | 0 | - | stat/lstat/fstat/fstatat/chmod*/mkdir*/mkfifo*/utimensat/futimens, XSI mknod/mknodat and LFS64 aliases |
| `sys/statvfs.h` | POSIX | npklibc | verified | 18 | 0 | 0 | - | statvfs, fstatvfs, Linux x86-64 struct statvfs and LFS64 statvfs64/fstatvfs64 aliases |
| `sys/time.h` | POSIX | npklibc | verified | 13 | 0 | 0 | - | gettimeofday, getitimer/setitimer, utimes and BSD timeradd/timersub/timercmp helpers |
| `sys/times.h` | POSIX | npklibc | verified | 2 | 0 | 0 | - | times and struct tms |
| `sys/types.h` | POSIX | npklibc | verified | 9 | 0 | 0 | - | Core POSIX LP64 types including key_t, timer_t, guarded off64_t and pthread types |
| `sys/uio.h` | POSIX | npklibc | verified | 20 | 0 | 0 | - | readv/writev, guarded BSD preadv/pwritev, GNU preadv2/pwritev2 and LFS64 aliases |
| `sys/un.h` | POSIX | npklibc | verified | 2 | 0 | 0 | - | struct sockaddr_un for Unix domain sockets and SUN_LEN |
| `sys/utsname.h` | POSIX | npklibc | verified | 2 | 0 | 0 | - | uname and struct utsname with GNU-guarded domainname |
| `sys/wait.h` | POSIX | npklibc | verified | 14 | 0 | 0 | - | wait, waitpid, waitid, W* status macros and guarded BSD wait3/wait4 |
| `syslog.h` | XSI | npklibc | verified | 41 | 0 | 0 | - | XSI system logging (openlog, syslog, closelog, setlogmask and BSD vsyslog/LOG_PERROR) |
| `tar.h` | POSIX | npklibc | verified | 25 | 0 | 0 | - | POSIX ustar archive format constants |
| `termios.h` | POSIX | npklibc | verified | 154 | 0 | 0 | - | tcgetattr/tcsetattr/tcdrain/tcflow/tcflush/tcsendbreak/tcgetsid/cf* and guarded cfmakeraw |
| `tgmath.h` | C17 | shared-compiler | verified | 60 | 0 | 0 | - | All 60 C17/C23 type-generic macros reconciled (#undef complex safe) |
| `threads.h` | C17 | npklibc | verified | 43 | 0 | 0 | - | All 25 C17 thread/mutex/cond/tss functions, types and constants without pthread leaks |
| `time.h` | C17 | npklibc | verified | 57 | 0 | 0 | - | All 10 C17 functions, C23 TIME_{MONOTONIC,ACTIVE,THREAD_ACTIVE}/timespec_getres/timegm, plus POSIX clocks/r-variants |
| `uchar.h` | C17 | npklibc | verified | 12 | 0 | 0 | - | All C17 char16_t/char32_t and C23 char8_t UTF conversion APIs plus __STDC_VERSION_UCHAR_H__ |
| `unistd.h` | POSIX | npklibc | verified | 363 | 2 | 0 | - | Core POSIX descriptors, processes, IDs, locks, confstr/pathconf/sysconf option groups, posix_close, swab, optreset and LFS64 aliases (crypt unsupported) |
| `utime.h` | POSIX | npklibc | verified | 2 | 0 | 0 | - | POSIX.1-2008 utime and struct utimbuf (removed in POSIX.1-2024; kept for SQLite/legacy callers) |
| `utmpx.h` | XSI | npklibc | verified | 17 | 0 | 0 | - | XSI user accounting interface (empty database matching musl 1.2.5) |
| `wchar.h` | C17 | npklibc | verified | 97 | 0 | 0 | - | All 59 C17 wide functions, C23 QChar qualifiers and %i binary scanning, plus POSIX/XSI/GNU extensions |
| `wctype.h` | C17 | npklibc | verified | 40 | 0 | 0 | - | All 18 C17 wide classification/mapping functions plus POSIX.1-2008 *_l variants |
| `wordexp.h` | POSIX | npklibc | verified | 14 | 0 | 0 | - | wordexp/wordfree with arithmetic/tilde/glob expansion and command substitution disabled by policy |

## Unsupported optional POSIX option groups

| Item | Kind | Option group | Profile | Rationale |
| --- | --- | --- | --- | --- |
| `ndbm.h` | header | XSI NDBM | `XSI` | External libgdbm-compat on Linux; omitted by both glibc 2.43 and musl 1.2.5 |
| `fcntl.h:FD_CLOFORK` | macro | Close on fork | `posix2024` | Linux has no close-on-fork descriptor flag; the names stay undefined so that a program can test for them |
| `fcntl.h:F_DUPFD_CLOFORK` | macro | Close on fork | `posix2024` | Linux has no close-on-fork descriptor flag; the names stay undefined so that a program can test for them |
| `fcntl.h:O_CLOFORK` | macro | Close on fork | `posix2024` | Linux has no close-on-fork descriptor flag; the names stay undefined so that a program can test for them |
| `ndbm.h:dbm_clearerr` | function | XSI NDBM | `xopen700` | External libgdbm-compat on Linux; omitted by both glibc 2.43 and musl 1.2.5 |
| `ndbm.h:dbm_close` | function | XSI NDBM | `xopen700` | External libgdbm-compat on Linux; omitted by both glibc 2.43 and musl 1.2.5 |
| `ndbm.h:dbm_delete` | function | XSI NDBM | `xopen700` | External libgdbm-compat on Linux; omitted by both glibc 2.43 and musl 1.2.5 |
| `ndbm.h:dbm_error` | function | XSI NDBM | `xopen700` | External libgdbm-compat on Linux; omitted by both glibc 2.43 and musl 1.2.5 |
| `ndbm.h:dbm_fetch` | function | XSI NDBM | `xopen700` | External libgdbm-compat on Linux; omitted by both glibc 2.43 and musl 1.2.5 |
| `ndbm.h:dbm_firstkey` | function | XSI NDBM | `xopen700` | External libgdbm-compat on Linux; omitted by both glibc 2.43 and musl 1.2.5 |
| `ndbm.h:dbm_nextkey` | function | XSI NDBM | `xopen700` | External libgdbm-compat on Linux; omitted by both glibc 2.43 and musl 1.2.5 |
| `ndbm.h:dbm_open` | function | XSI NDBM | `xopen700` | External libgdbm-compat on Linux; omitted by both glibc 2.43 and musl 1.2.5 |
| `ndbm.h:dbm_store` | function | XSI NDBM | `xopen700` | External libgdbm-compat on Linux; omitted by both glibc 2.43 and musl 1.2.5 |
| `pthread.h:pthread_mutex_getprioceiling` | function | _POSIX_THREAD_PRIO_PROTECT (-1) | `posix2008` | Mutexes have no priority ceiling; pthread_mutexattr_setprotocol accepts PTHREAD_PRIO_NONE only |
| `pthread.h:pthread_mutex_setprioceiling` | function | _POSIX_THREAD_PRIO_PROTECT (-1) | `posix2008` | Mutexes have no priority ceiling; pthread_mutexattr_setprotocol accepts PTHREAD_PRIO_NONE only |
| `pthread.h:pthread_mutexattr_getprioceiling` | function | _POSIX_THREAD_PRIO_PROTECT (-1) | `posix2008` | Mutexes have no priority ceiling; pthread_mutexattr_setprotocol accepts PTHREAD_PRIO_NONE only |
| `pthread.h:pthread_mutexattr_setprioceiling` | function | _POSIX_THREAD_PRIO_PROTECT (-1) | `posix2008` | Mutexes have no priority ceiling; pthread_mutexattr_setprotocol accepts PTHREAD_PRIO_NONE only |
| `sched.h:SCHED_SPORADIC` | macro | _POSIX_SPORADIC_SERVER (-1) | `posix2008` | Linux has no sporadic server policy; absent from glibc and musl |
| `stdlib.h:setkey` | function | _XOPEN_CRYPT (-1) | `xopen700` | External libxcrypt on modern Linux (removed from glibc 2.39+); _XOPEN_CRYPT == -1 and sysconf(_SC_XOPEN_CRYPT) == -1 |
| `sys/mman.h:POSIX_TYPED_MEM_ALLOCATE` | macro | _POSIX_TYPED_MEMORY_OBJECTS (-1) | `posix2008` | Linux x86-64 has no typed memory pools; absent from glibc and musl |
| `sys/mman.h:POSIX_TYPED_MEM_ALLOCATE_CONTIG` | macro | _POSIX_TYPED_MEMORY_OBJECTS (-1) | `posix2008` | Linux x86-64 has no typed memory pools; absent from glibc and musl |
| `sys/mman.h:POSIX_TYPED_MEM_MAP_ALLOCATABLE` | macro | _POSIX_TYPED_MEMORY_OBJECTS (-1) | `posix2008` | Linux x86-64 has no typed memory pools; absent from glibc and musl |
| `sys/mman.h:posix_mem_offset` | function | _POSIX_TYPED_MEMORY_OBJECTS (-1) | `posix2008` | Linux x86-64 has no typed memory pools; absent from glibc and musl |
| `sys/mman.h:posix_typed_mem_get_info` | function | _POSIX_TYPED_MEMORY_OBJECTS (-1) | `posix2008` | Linux x86-64 has no typed memory pools; absent from glibc and musl |
| `sys/mman.h:posix_typed_mem_open` | function | _POSIX_TYPED_MEMORY_OBJECTS (-1) | `posix2008` | Linux x86-64 has no typed memory pools; absent from glibc and musl |
| `sys/mman.h:struct posix_typed_mem_info` | tag | _POSIX_TYPED_MEMORY_OBJECTS (-1) | `posix2008` | Linux x86-64 has no typed memory pools; absent from glibc and musl |
| `sys/socket.h:MSG_CMSG_CLOFORK` | macro | Close on fork | `posix2024` | Linux has no close-on-fork descriptor flag; the names stay undefined so that a program can test for them |
| `sys/socket.h:SOCK_CLOFORK` | macro | Close on fork | `posix2024` | Linux has no close-on-fork descriptor flag; the names stay undefined so that a program can test for them |
| `unistd.h:crypt` | function | _XOPEN_CRYPT (-1) | `xopen700` | External libxcrypt on modern Linux (removed from glibc 2.39+); _XOPEN_CRYPT == -1 and sysconf(_SC_XOPEN_CRYPT) == -1 |
| `unistd.h:encrypt` | function | _XOPEN_CRYPT (-1) | `xopen700` | External libxcrypt on modern Linux (removed from glibc 2.39+); _XOPEN_CRYPT == -1 and sysconf(_SC_XOPEN_CRYPT) == -1 |

## Open C17 items (package 802)

| Header | Name | Kind | Profile | Section / notes |
| --- | --- | --- | --- | --- |

## Open C23 delta items (package 803)

| Header | Name | Kind | Profile | Section / notes |
| --- | --- | --- | --- | --- |

## Open POSIX, GNU and BSD items (package 804)

| Header | Name | Kind | Profile | Section / notes |
| --- | --- | --- | --- | --- |
