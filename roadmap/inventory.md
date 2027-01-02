# Profile and declaration inventory

Generated from [inventory.json](inventory.json) by `scripts/inventory.py`. Every required header, macro, type, tag, enum constant, function and object has either a verified test entry or an open row pointing to an active Stage 8 package.

## Summary

| Metric | Count |
| --- | ---: |
| Inventoried headers (present / open) | 99 (82 / 17) |
| Inventoried declarations (tested / open) | 2005 (1973 / 32) |
| Feature-guarded declarations with isolation checks | 404 |
| Exported ABI symbols accounted for (public / private+startup) | 1250 (1179 / 71) |
| Open items assigned to package 802 (C17 gaps) | 0 |
| Open items assigned to package 803 (C23 delta) | 0 |
| Open items assigned to package 804 (POSIX/GNU/BSD gaps) | 32 |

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

| Header | Standard | Owner | Status | Tested decls | Open decls | Open row | Notes |
| --- | --- | --- | --- | ---: | ---: | --- | --- |
| `aio.h` | POSIX | npklibc | partial | 9 | 0 | 804 | All 8 POSIX AIO functions and LFS64 macros; prioritized AIO deferred to 804 |
| `alloca.h` | BSD/GNU | npklibc | verified | 0 | 0 | - | Stack allocation builtin macro alloca |
| `arpa/inet.h` | POSIX | npklibc | verified | 9 | 0 | - | hton*/ntoh* via netinet/in.h, inet_pton/ntop/addr/ntoa and guarded BSD helpers |
| `assert.h` | C17 | npklibc | verified | 2 | 0 | - | C17 7.2 complete; C23 static_assert keyword transition guarded |
| `complex.h` | C17 | shared-compiler | verified | 72 | 0 | - | All 66 C17 complex functions and CMPLX macros; optional imaginary omitted (reconciled in 802) |
| `cpio.h` | POSIX | npklibc | open | 0 | 1 | 804 | POSIX cpio archive format constants |
| `ctype.h` | C17 | npklibc | verified | 28 | 0 | - | All 14 C17 functions plus POSIX.1-2008 *_l variants |
| `devctl.h` | POSIX | npklibc | open | 0 | 1 | 804 | POSIX.1-2024 posix_devctl interface |
| `dirent.h` | POSIX | npklibc | partial | 10 | 0 | 804 | Directory streams, dirfd, scandir/alphasort; readdir_r/versionsort/posix_getdents in 804 |
| `dlfcn.h` | POSIX | npklibc | partial | 8 | 2 | 804 | dlopen/dlsym/dlclose/dlerror and RTLD_* guards; dladdr/dlinfo extensions in 804 |
| `endian.h` | POSIX | npklibc | open | 0 | 1 | 804 | POSIX.1-2024 byte-order conversion macros |
| `errno.h` | C17 | npklibc | verified | 4 | 0 | - | EDOM, EILSEQ, ERANGE, per-thread errno and Linux x86-64 codes |
| `fcntl.h` | POSIX | npklibc | partial | 9 | 1 | 804 | open/openat/creat/fcntl/posix_fadvise/posix_fallocate; O_EXEC/F_OFD_* in 804 |
| `fenv.h` | C17 | npklibc | verified | 27 | 0 | - | All 11 C17 functions plus C23 fesetexcept, fetestexceptflag and __STDC_VERSION_FENV_H__ |
| `float.h` | C17 | shared-compiler | verified | 47 | 0 | - | All 40 C17 macros (dynamic FLT_ROUNDS) plus C23 *_NORM_MAX, *_SNAN and __STDC_VERSION_FLOAT_H__ |
| `fmtmsg.h` | XSI | npklibc | open | 0 | 1 | 804 | XSI formatted diagnostic message facility |
| `fnmatch.h` | POSIX | npklibc | verified | 1 | 0 | - | fnmatch and POSIX flags |
| `ftw.h` | POSIX | npklibc | verified | 2 | 0 | - | ftw and nftw with FTW_PHYS/MOUNT/CHDIR/DEPTH and bounded descriptor eviction |
| `getopt.h` | BSD/GNU | npklibc | partial | 2 | 1 | 804 | getopt_long and getopt_long_only with permutation; BSD optreset in 804 |
| `glob.h` | POSIX | npklibc | partial | 2 | 3 | 804 | POSIX glob/globfree; BSD/GNU GLOB_NOMAGIC/GLOB_ALTDIRFUNC/glob64 in 804 |
| `grp.h` | POSIX | npklibc | partial | 14 | 0 | 804 | Local /etc/group lookup, enumeration and guarded BSD/GNU helpers; NSS/backends in 804 |
| `iconv.h` | POSIX | npklibc | partial | 3 | 0 | 804 | iconv_open/iconv/iconv_close for UTF-8/16/32 and 7 single-byte charsets; more encodings in 804 |
| `inttypes.h` | C17 | npklibc | verified | 203 | 0 | - | All C17 types, functions and 154 PRI/SCN macros plus all C23 PRIb/PRIB/SCNb binary macros |
| `iso646.h` | C17 | shared-compiler | verified | 11 | 0 | - | All 11 C17 7.9 alternative operator macros reconciled across npkcee/GCC/Clang |
| `langinfo.h` | POSIX | npklibc | partial | 3 | 0 | 804 | nl_langinfo and POSIX.1-2008 nl_langinfo_l; full locale catalog expansion in 804 |
| `libgen.h` | POSIX | npklibc | verified | 2 | 0 | - | basename and dirname |
| `libintl.h` | POSIX | npklibc | open | 0 | 1 | 804 | POSIX.1-2024 message translation (gettext/dgettext/textdomain) |
| `limits.h` | C17 | shared-compiler | verified | 37 | 0 | - | All 19 C17 limits, C23 *_WIDTH macros and guarded POSIX limits |
| `locale.h` | C17 | npklibc | partial | 18 | 0 | 804 | All C17 and POSIX.1-2008 locale_t APIs; runtime locale data beyond C/C.UTF-8/en_US in 804 |
| `math.h` | C17 | npklibc | verified | 201 | 0 | - | All 171 C17 real functions, classification macros and C23 __STDC_VERSION_MATH_H__ |
| `memory.h` | BSD/GNU | npklibc | verified | 0 | 0 | - | Compatibility alias forwarding to string.h |
| `monetary.h` | POSIX | npklibc | open | 0 | 1 | 804 | Monetary formatting (strfmon, strfmon_l) |
| `mqueue.h` | POSIX | npklibc | verified | 10 | 0 | - | All 10 POSIX message queue functions with priority and SIGEV_THREAD notifications |
| `ndbm.h` | XSI | npklibc | open | 0 | 1 | 804 | XSI legacy key-value database option |
| `net/if.h` | POSIX | npklibc | open | 0 | 1 | 804 | Network interface index/name lookup |
| `netdb.h` | POSIX | npklibc | partial | 13 | 2 | 804 | getaddrinfo/getnameinfo/freeaddrinfo/gai_strerror and legacy host/service calls; proto/net DBs in 804 |
| `netinet/in.h` | POSIX | npklibc | partial | 6 | 0 | 804 | IPv4/IPv6 addresses, byte order, IN6_IS_ADDR_* and options; multicast/IPPROTO_* expansion in 804 |
| `netinet/tcp.h` | POSIX | npklibc | partial | 0 | 0 | 804 | TCP_NODELAY and core socket options; additional Linux TCP_* options in 804 |
| `nl_types.h` | POSIX | npklibc | open | 0 | 1 | 804 | Message catalog interfaces (catopen, catgets, catclose) |
| `paths.h` | BSD/GNU | npklibc | verified | 0 | 0 | - | Standard path macros (_PATH_BSHELL, _PATH_DEVNULL, _PATH_TTY, _PATH_TMP, etc.) |
| `poll.h` | POSIX | npklibc | verified | 3 | 0 | - | poll, POSIX.1-2024 ppoll and GNU POLLRDHUP |
| `pthread.h` | POSIX | npklibc | partial | 99 | 0 | 804 | Lifecycle, mutex/cond/rwlock/barrier/spin, cancellation, keys, sched; shared mutex/cond and PI/PP in 804 |
| `pwd.h` | POSIX | npklibc | partial | 11 | 0 | 804 | Local /etc/passwd lookup, enumeration and guarded GNU helpers; NSS/backends in 804 |
| `regex.h` | POSIX | npklibc | partial | 5 | 0 | 804 | BRE/ERE regcomp/regexec/regerror/regfree and BSD REG_STARTEND; Unicode classes/collation in 804 |
| `sched.h` | POSIX | npklibc | verified | 12 | 0 | - | POSIX scheduling policy/priority/RR interval and guarded GNU CPU_SET/affinity |
| `search.h` | XSI | npklibc | open | 0 | 2 | 804 | XSI hash, tree and linear search tables (hsearch, tsearch, lsearch, insque) |
| `semaphore.h` | POSIX | npklibc | verified | 11 | 0 | - | Unnamed and named POSIX semaphores including POSIX.1-2024 sem_clockwait |
| `setjmp.h` | C17 | npklibc | verified | 8 | 0 | - | C17 setjmp macro and longjmp plus guarded POSIX sigsetjmp/_setjmp |
| `signal.h` | C17 | npklibc | partial | 35 | 0 | 804 | All C17 signal APIs plus POSIX actions/waits/killpg; remaining POSIX signal options in 804 |
| `spawn.h` | POSIX | npklibc | partial | 17 | 1 | 804 | posix_spawn/spawnp, file actions and attributes; POSIX.1-2024 chdir actions in 804 |
| `stdalign.h` | C17 | shared-compiler | verified | 4 | 0 | - | C17 7.15 alignas/alignof macros with C23 keyword transition reconciled across npkcee/GCC/Clang |
| `stdarg.h` | C17 | shared-compiler | verified | 6 | 0 | - | C17/C23 va_list and va_* macros; aggregate, complex and vector varargs verified in 802 |
| `stdatomic.h` | C17 | shared-compiler | verified | 89 | 0 | - | All C17 lock-free macros, 37 atomic types, 6 functions and generic ops plus C23 atomic_char8_t (ATOMIC_VAR_INIT hidden in C23) |
| `stdbit.h` | C23 | shared-compiler | verified | 88 | 0 | - | C23 7.18 bit and byte utilities (all 70 typed functions, 14 generic macros and endianness macros) |
| `stdbool.h` | C17 | shared-compiler | verified | 4 | 0 | - | C17 bool/true/false and C23 keyword transition reconciled across npkcee/GCC/Clang in 802 |
| `stdc-predef.h` | Predef | npklibc | verified | 0 | 0 | - | Hosted compiler pre-include (__STDC_ISO_10646__, __STDC_IEC_559__, __STDC_UTF_16__, __STDC_UTF_32__) |
| `stdckdint.h` | C23 | shared-compiler | verified | 4 | 0 | - | C23 7.20 checked integer arithmetic macros (ckd_add, ckd_sub, ckd_mul) |
| `stddef.h` | C17 | shared-compiler | verified | 9 | 0 | - | All C17 types/macros plus C23 nullptr_t, unreachable and __STDC_VERSION_STDDEF_H__ |
| `stdint.h` | C17 | shared-compiler | verified | 123 | 0 | - | All 30 C17 types, 61 limit/constant macros and all C23 *_WIDTH macros |
| `stdio.h` | C17 | npklibc | verified | 88 | 0 | - | All 45 C17 functions (including L_tmpnam/tmpnam), C23 %b/%B and %i binary scanning, plus POSIX/GNU extensions |
| `stdlib.h` | C17 | npklibc | verified | 77 | 0 | - | All 39 C17 functions, C23 free_sized/free_aligned_sized/memalignment/strfrom*/QChar bsearch, plus POSIX/XSI/GNU |
| `stdnoreturn.h` | C17 | shared-compiler | verified | 1 | 0 | - | C17 7.23 noreturn macro reconciled across npkcee/GCC/Clang in 802 |
| `string.h` | C17 | npklibc | verified | 41 | 0 | - | All 22 C17 functions, C23 memset_explicit and QChar qualifiers, plus POSIX/GNU helpers |
| `strings.h` | POSIX | npklibc | partial | 5 | 0 | 804 | strcasecmp/strncasecmp/*_l and guarded ffs; ffsll/legacy bstring audit in 804 |
| `sys/epoll.h` | Linux | npklibc | verified | 6 | 0 | - | Linux epoll_create/create1/ctl/wait/pwait/pwait2 and packed epoll_event |
| `sys/file.h` | BSD/GNU | npklibc | verified | 1 | 0 | - | BSD advisory file locking (flock and LOCK_* constants) |
| `sys/ioctl.h` | Linux | npklibc | partial | 1 | 0 | 804 | ioctl and selected descriptor/terminal/PTY requests; broader Linux ioctl constants in 804 |
| `sys/ipc.h` | XSI | npklibc | open | 0 | 1 | 804 | XSI System V IPC key and permission structures |
| `sys/mman.h` | POSIX | npklibc | partial | 16 | 0 | 804 | mmap/mprotect/munmap/msync/mlock*/posix_madvise/shm_* and guarded madvise/mremap; typed mem in 804 |
| `sys/msg.h` | XSI | npklibc | open | 0 | 1 | 804 | XSI System V message queues |
| `sys/param.h` | BSD/GNU | npklibc | verified | 0 | 0 | - | BSD MIN/MAX/howmany/roundup/bit-set helpers and MAXPATHLEN |
| `sys/poll.h` | BSD/GNU | npklibc | verified | 0 | 0 | - | Compatibility alias forwarding to poll.h |
| `sys/resource.h` | POSIX | npklibc | partial | 5 | 0 | 804 | getrlimit/setrlimit/getrusage/getpriority/setpriority; prlimit/RLIMIT_* audit in 804 |
| `sys/select.h` | POSIX | npklibc | verified | 2 | 0 | - | select, pselect, fd_set and FD_* operations |
| `sys/sem.h` | XSI | npklibc | open | 0 | 1 | 804 | XSI System V semaphore sets |
| `sys/shm.h` | XSI | npklibc | open | 0 | 1 | 804 | XSI System V shared memory segments |
| `sys/socket.h` | POSIX | npklibc | partial | 21 | 0 | 804 | Core sockets, sendmsg/recvmsg, CMSG_*, POSIX.1-2024 accept4, GNU sendmmsg/recvmmsg; sockatmark in 804 |
| `sys/stat.h` | POSIX | npklibc | partial | 14 | 2 | 804 | stat/lstat/fstat/fstatat/chmod*/mkdir*/mkfifo*/utimensat/futimens; mknod/stat64 in 804 |
| `sys/statvfs.h` | POSIX | npklibc | verified | 2 | 0 | - | statvfs, fstatvfs and Linux x86-64 struct statvfs |
| `sys/time.h` | POSIX | npklibc | partial | 4 | 0 | 804 | gettimeofday, getitimer/setitimer, utimes; timeradd/timersub BSD helpers in 804 |
| `sys/times.h` | POSIX | npklibc | verified | 1 | 0 | - | times and struct tms |
| `sys/types.h` | POSIX | npklibc | partial | 1 | 0 | 804 | Core POSIX LP64 types, guarded off64_t and pthread types; timer_t/key_t in 804 |
| `sys/uio.h` | POSIX | npklibc | verified | 11 | 0 | - | readv/writev, guarded BSD preadv/pwritev, GNU preadv2/pwritev2 and LFS64 aliases |
| `sys/un.h` | POSIX | npklibc | verified | 0 | 0 | - | struct sockaddr_un for Unix domain sockets |
| `sys/utsname.h` | POSIX | npklibc | verified | 1 | 0 | - | uname and struct utsname with GNU-guarded domainname |
| `sys/wait.h` | POSIX | npklibc | verified | 5 | 0 | - | wait, waitpid, waitid, W* status macros and guarded BSD wait3/wait4 |
| `syslog.h` | XSI | npklibc | open | 0 | 1 | 804 | XSI system logging (openlog, syslog, closelog, setlogmask) |
| `tar.h` | POSIX | npklibc | open | 0 | 1 | 804 | POSIX ustar archive format constants |
| `termios.h` | POSIX | npklibc | verified | 12 | 0 | - | tcgetattr/tcsetattr/tcdrain/tcflow/tcflush/tcsendbreak/tcgetsid/cf* and guarded cfmakeraw |
| `tgmath.h` | C17 | shared-compiler | verified | 60 | 0 | - | All 60 C17/C23 type-generic macros reconciled (#undef complex safe) |
| `threads.h` | C17 | npklibc | verified | 43 | 0 | - | All 25 C17 thread/mutex/cond/tss functions, types and constants without pthread leaks |
| `time.h` | C17 | npklibc | verified | 38 | 0 | - | All 10 C17 functions, C23 TIME_{MONOTONIC,ACTIVE,THREAD_ACTIVE}/timespec_getres/timegm, plus POSIX clocks/r-variants |
| `uchar.h` | C17 | npklibc | verified | 12 | 0 | - | All C17 char16_t/char32_t and C23 char8_t UTF conversion APIs plus __STDC_VERSION_UCHAR_H__ |
| `unistd.h` | POSIX | npklibc | partial | 86 | 2 | 804 | Core POSIX descriptors, processes, IDs, locks, confstr/pathconf/sysconf; crypt/swab/posix_close in 804 |
| `utime.h` | POSIX | npklibc | verified | 1 | 0 | - | POSIX.1-2008 utime and struct utimbuf (removed in POSIX.1-2024; kept for SQLite/legacy callers) |
| `utmpx.h` | XSI | npklibc | open | 0 | 1 | 804 | XSI user accounting database |
| `wchar.h` | C17 | npklibc | verified | 95 | 0 | - | All 59 C17 wide functions, C23 QChar qualifiers and %i binary scanning, plus POSIX/XSI/GNU extensions |
| `wctype.h` | C17 | npklibc | verified | 40 | 0 | - | All 18 C17 wide classification/mapping functions plus POSIX.1-2008 *_l variants |
| `wordexp.h` | POSIX | npklibc | partial | 2 | 0 | 804 | wordexp/wordfree with command substitution disabled by policy; additional parameter operators in 804 |

## Open C17 items (package 802)

| Header | Name | Kind | Profile | Section / notes |
| --- | --- | --- | --- | --- |

## Open C23 delta items (package 803)

| Header | Name | Kind | Profile | Section / notes |
| --- | --- | --- | --- | --- |

## Open POSIX, GNU and BSD items (package 804)

| Header | Name | Kind | Profile | Section / notes |
| --- | --- | --- | --- | --- |
| `cpio.h` | `MAGIC` | macro | `posix2008` | POSIX cpio header magic |
| `devctl.h` | `posix_devctl` | function | `posix2024` | POSIX.1-2024 device control |
| `dlfcn.h` | `dladdr` | function | `gnu` | Symbol address lookup extension |
| `dlfcn.h` | `dlinfo` | function | `gnu` | Dynamic object metadata query |
| `endian.h` | `htobe32` | macro | `posix2024` | POSIX.1-2024 endian conversion |
| `fcntl.h` | `open64` | function | `lfs64` | LFS64 alias for open |
| `fmtmsg.h` | `fmtmsg` | function | `xopen700` | XSI formatted message output |
| `getopt.h` | `optreset` | object | `bsd` | BSD getopt reset variable |
| `glob.h` | `GLOB_ALTDIRFUNC` | macro | `bsd` | dash --enable-glob BSD callback extension |
| `glob.h` | `GLOB_NOMAGIC` | macro | `bsd` | dash --enable-glob BSD extension |
| `glob.h` | `glob64` | function | `lfs64` | LFS64 alias for glob |
| `libintl.h` | `gettext` | function | `posix2024` | POSIX.1-2024 message catalog lookup |
| `monetary.h` | `strfmon` | function | `posix2008` | POSIX monetary formatting |
| `ndbm.h` | `dbm_open` | function | `xopen700` | XSI dbm database open |
| `net/if.h` | `if_nametoindex` | function | `posix2008` | POSIX network interface name lookup |
| `netdb.h` | `getnetbyname` | function | `posix2008` | Network database lookup |
| `netdb.h` | `getprotobyname` | function | `posix2008` | Protocol database lookup |
| `nl_types.h` | `catopen` | function | `posix2008` | POSIX message catalog open |
| `search.h` | `hsearch` | function | `xopen700` | XSI hash table search |
| `search.h` | `tsearch` | function | `xopen700` | XSI binary search tree |
| `spawn.h` | `posix_spawn_file_actions_addchdir_np` | function | `gnu` | Child working-directory spawn action |
| `sys/ipc.h` | `ftok` | function | `xopen700` | XSI System V IPC key generator |
| `sys/msg.h` | `msgget` | function | `xopen700` | XSI System V message queue |
| `sys/sem.h` | `semget` | function | `xopen700` | XSI System V semaphore set |
| `sys/shm.h` | `shmget` | function | `xopen700` | XSI System V shared memory |
| `sys/stat.h` | `mknod` | function | `xopen700` | XSI special file creation |
| `sys/stat.h` | `stat64` | function | `lfs64` | LFS64 alias for stat |
| `syslog.h` | `syslog` | function | `xopen700` | XSI system log writer |
| `tar.h` | `TMAGIC` | macro | `posix2008` | POSIX ustar header magic |
| `unistd.h` | `crypt` | function | `xopen700` | XSI password hashing option |
| `unistd.h` | `posix_close` | function | `posix2024` | POSIX.1-2024 close with POSIX_CLOSE_RESTART |
| `utmpx.h` | `getutxent` | function | `xopen700` | XSI user accounting enumeration |
