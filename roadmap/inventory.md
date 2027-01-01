# Profile and declaration inventory

Generated from [inventory.json](inventory.json) by `scripts/inventory.py`. Every required header, macro, type, tag, enum constant, function and object has either a verified test entry or an open row pointing to an active Stage 8 package.

## Summary

| Metric | Count |
| --- | ---: |
| Inventoried headers (present / open) | 98 (77 / 21) |
| Inventoried declarations (tested / open) | 1889 (1742 / 147) |
| Feature-guarded declarations with isolation checks | 277 |
| Exported ABI symbols accounted for (public / private+startup) | 1157 (1098 / 59) |
| Open items assigned to package 802 (C17 gaps) | 17 |
| Open items assigned to package 803 (C23 delta) | 98 |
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

## Compiler-header ownership reconciliation (for package 802)

Callers build with `-nostdinc -Iinclude` so npklibc currently owns every header below. These 14 headers also overlap with compiler resource headers in `npkcee`, GCC and Clang and require explicit reconciliation in packages 802 and 803.

| Header | Standard | Status | Target package | Notes |
| --- | --- | --- | --- | --- |
| `complex.h` | C17 | partial | 802 | All 66 C17 complex functions and CMPLX macros; optional imaginary disposition in 802 |
| `float.h` | C17 | partial | 802 | All 40 C17 macros; compiler reconciliation in 802, C23 *_NORM_MAX/SNAN in 803 |
| `iso646.h` | C17 | open | 802 | C17 7.9 alternative operator macros; reconcile with npkcee/GCC/Clang in 802 |
| `limits.h` | C17 | partial | 803 | All 19 C17 limits and guarded POSIX limits; C23 *_WIDTH macros in 803 |
| `stdalign.h` | C17 | open | 802 | C17 7.15 alignas/alignof macros; reconcile with npkcee/GCC/Clang in 802 |
| `stdarg.h` | C17 | partial | 802 | C17/C23 va_list and va_* macros; aggregate/vector varargs and compiler ownership in 802 |
| `stdatomic.h` | C17 | partial | 803 | All C17 lock-free macros, 37 atomic types, 6 functions and generic ops; C23 atomic_char8_t in 803 |
| `stdbit.h` | C23 | open | 803 | C23 7.18 bit and byte utilities |
| `stdbool.h` | C17 | partial | 802 | C17 bool/true/false and C23 keyword transition; compiler reconciliation in 802 |
| `stdckdint.h` | C23 | open | 803 | C23 7.20 checked integer arithmetic macros |
| `stddef.h` | C17 | partial | 803 | All C17 types/macros; C23 nullptr_t and unreachable in 803 |
| `stdint.h` | C17 | partial | 803 | All 30 C17 types and 61 limit/constant macros; C23 *_WIDTH macros in 803 |
| `stdnoreturn.h` | C17 | partial | 802 | C17 7.23 noreturn macro; compiler reconciliation in 802 |
| `tgmath.h` | C17 | partial | 802 | All 60 C17 type-generic macros; compiler reconciliation in 802, C23 delta in 803 |

## Header inventory

| Header | Standard | Owner | Status | Tested decls | Open decls | Open row | Notes |
| --- | --- | --- | --- | ---: | ---: | --- | --- |
| `aio.h` | POSIX | npklibc | partial | 9 | 0 | 804 | All 8 POSIX AIO functions and LFS64 macros; prioritized AIO deferred to 804 |
| `alloca.h` | BSD/GNU | npklibc | verified | 0 | 0 | - | Stack allocation builtin macro alloca |
| `arpa/inet.h` | POSIX | npklibc | verified | 9 | 0 | - | hton*/ntoh* via netinet/in.h, inet_pton/ntop/addr/ntoa and guarded BSD helpers |
| `assert.h` | C17 | npklibc | verified | 2 | 0 | - | C17 7.2 complete; C23 static_assert keyword transition guarded |
| `complex.h` | C17 | shared-compiler | partial | 72 | 0 | 802 | All 66 C17 complex functions and CMPLX macros; optional imaginary disposition in 802 |
| `cpio.h` | POSIX | npklibc | open | 0 | 1 | 804 | POSIX cpio archive format constants |
| `ctype.h` | C17 | npklibc | verified | 28 | 0 | - | All 14 C17 functions plus POSIX.1-2008 *_l variants |
| `devctl.h` | POSIX | npklibc | open | 0 | 1 | 804 | POSIX.1-2024 posix_devctl interface |
| `dirent.h` | POSIX | npklibc | partial | 10 | 0 | 804 | Directory streams, dirfd, scandir/alphasort; readdir_r/versionsort/posix_getdents in 804 |
| `dlfcn.h` | POSIX | npklibc | partial | 8 | 2 | 804 | dlopen/dlsym/dlclose/dlerror and RTLD_* guards; dladdr/dlinfo extensions in 804 |
| `endian.h` | POSIX | npklibc | open | 0 | 1 | 804 | POSIX.1-2024 byte-order conversion macros |
| `errno.h` | C17 | npklibc | verified | 4 | 0 | - | EDOM, EILSEQ, ERANGE, per-thread errno and Linux x86-64 codes |
| `fcntl.h` | POSIX | npklibc | partial | 9 | 1 | 804 | open/openat/creat/fcntl/posix_fadvise/posix_fallocate; O_EXEC/F_OFD_* in 804 |
| `fenv.h` | C17 | npklibc | partial | 24 | 3 | 802 | All 11 C17 functions and x87/SSE flags; FENV_ACCESS and C23 delta in 802/803 |
| `float.h` | C17 | shared-compiler | partial | 40 | 7 | 802 | All 40 C17 macros; compiler reconciliation in 802, C23 *_NORM_MAX/SNAN in 803 |
| `fmtmsg.h` | XSI | npklibc | open | 0 | 1 | 804 | XSI formatted diagnostic message facility |
| `fnmatch.h` | POSIX | npklibc | verified | 1 | 0 | - | fnmatch and POSIX flags |
| `ftw.h` | POSIX | npklibc | verified | 2 | 0 | - | ftw and nftw with FTW_PHYS/MOUNT/CHDIR/DEPTH and bounded descriptor eviction |
| `getopt.h` | BSD/GNU | npklibc | partial | 2 | 1 | 804 | getopt_long and getopt_long_only with permutation; BSD optreset in 804 |
| `glob.h` | POSIX | npklibc | partial | 2 | 3 | 804 | POSIX glob/globfree; BSD/GNU GLOB_NOMAGIC/GLOB_ALTDIRFUNC/glob64 in 804 |
| `grp.h` | POSIX | npklibc | partial | 14 | 0 | 804 | Local /etc/group lookup, enumeration and guarded BSD/GNU helpers; NSS/backends in 804 |
| `iconv.h` | POSIX | npklibc | partial | 3 | 0 | 804 | iconv_open/iconv/iconv_close for UTF-8/16/32 and 7 single-byte charsets; more encodings in 804 |
| `inttypes.h` | C17 | npklibc | partial | 161 | 12 | 803 | All C17 types, functions and 154 PRI/SCN macros; C23 PRIb/PRIB in 803 |
| `iso646.h` | C17 | shared-compiler | open | 0 | 11 | 802 | C17 7.9 alternative operator macros; reconcile with npkcee/GCC/Clang in 802 |
| `langinfo.h` | POSIX | npklibc | partial | 3 | 0 | 804 | nl_langinfo and POSIX.1-2008 nl_langinfo_l; full locale catalog expansion in 804 |
| `libgen.h` | POSIX | npklibc | verified | 2 | 0 | - | basename and dirname |
| `libintl.h` | POSIX | npklibc | open | 0 | 1 | 804 | POSIX.1-2024 message translation (gettext/dgettext/textdomain) |
| `limits.h` | C17 | shared-compiler | partial | 24 | 13 | 803 | All 19 C17 limits and guarded POSIX limits; C23 *_WIDTH macros in 803 |
| `locale.h` | C17 | npklibc | partial | 18 | 0 | 804 | All C17 and POSIX.1-2008 locale_t APIs; runtime locale data beyond C/C.UTF-8/en_US in 804 |
| `math.h` | C17 | npklibc | partial | 200 | 1 | 802 | All 171 C17 real functions and classification macros; full Annex F audit in 802, C23 in 803 |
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
| `stdalign.h` | C17 | shared-compiler | open | 0 | 4 | 802 | C17 7.15 alignas/alignof macros; reconcile with npkcee/GCC/Clang in 802 |
| `stdarg.h` | C17 | shared-compiler | partial | 6 | 0 | 802 | C17/C23 va_list and va_* macros; aggregate/vector varargs and compiler ownership in 802 |
| `stdatomic.h` | C17 | shared-compiler | partial | 86 | 3 | 803 | All C17 lock-free macros, 37 atomic types, 6 functions and generic ops; C23 atomic_char8_t in 803 |
| `stdbit.h` | C23 | shared-compiler | open | 0 | 18 | 803 | C23 7.18 bit and byte utilities |
| `stdbool.h` | C17 | shared-compiler | partial | 4 | 0 | 802 | C17 bool/true/false and C23 keyword transition; compiler reconciliation in 802 |
| `stdckdint.h` | C23 | shared-compiler | open | 0 | 4 | 803 | C23 7.20 checked integer arithmetic macros |
| `stddef.h` | C17 | shared-compiler | partial | 6 | 3 | 803 | All C17 types/macros; C23 nullptr_t and unreachable in 803 |
| `stdint.h` | C17 | shared-compiler | partial | 89 | 18 | 803 | All 30 C17 types and 61 limit/constant macros; C23 *_WIDTH macros in 803 |
| `stdio.h` | C17 | npklibc | partial | 86 | 2 | 802 | 44 of 45 C17 functions plus POSIX/GNU extensions; L_tmpnam/tmpnam in 802, C23 %b in 803 |
| `stdlib.h` | C17 | npklibc | partial | 70 | 7 | 803 | All 39 C17 functions plus POSIX/XSI/GNU extensions; C23 free_sized/strfrom* in 803 |
| `stdnoreturn.h` | C17 | shared-compiler | partial | 1 | 0 | 802 | C17 7.23 noreturn macro; compiler reconciliation in 802 |
| `string.h` | C17 | npklibc | partial | 39 | 2 | 803 | All 22 C17 functions plus POSIX/GNU/C23 helpers; C23 memset_explicit and QChar in 803 |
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
| `tgmath.h` | C17 | shared-compiler | partial | 60 | 0 | 802 | All 60 C17 type-generic macros; compiler reconciliation in 802, C23 delta in 803 |
| `threads.h` | C17 | npklibc | verified | 43 | 0 | - | All 25 C17 thread/mutex/cond/tss functions, types and constants without pthread leaks |
| `time.h` | C17 | npklibc | partial | 33 | 5 | 803 | All 10 C17 functions plus POSIX clocks/r-variants and C23 timegm; timespec_getres in 803 |
| `uchar.h` | C17 | npklibc | verified | 11 | 1 | - | All C17 char16_t/char32_t and C23 char8_t UTF conversion APIs |
| `unistd.h` | POSIX | npklibc | partial | 86 | 2 | 804 | Core POSIX descriptors, processes, IDs, locks, confstr/pathconf/sysconf; crypt/swab/posix_close in 804 |
| `utime.h` | POSIX | npklibc | verified | 1 | 0 | - | POSIX.1-2008 utime and struct utimbuf (removed in POSIX.1-2024; kept for SQLite/legacy callers) |
| `utmpx.h` | XSI | npklibc | open | 0 | 1 | 804 | XSI user accounting database |
| `wchar.h` | C17 | npklibc | partial | 94 | 1 | 803 | All 59 C17 wide functions plus POSIX/XSI/GNU extensions; C23 QChar qualifiers in 803 |
| `wctype.h` | C17 | npklibc | verified | 40 | 0 | - | All 18 C17 wide classification/mapping functions plus POSIX.1-2008 *_l variants |
| `wordexp.h` | POSIX | npklibc | partial | 2 | 0 | 804 | wordexp/wordfree with command substitution disabled by policy; additional parameter operators in 804 |

## Open C17 items (package 802)

| Header | Name | Kind | Profile | Section / notes |
| --- | --- | --- | --- | --- |
| `iso646.h` | `and` | macro | `c17` | C17 7.9 |
| `iso646.h` | `and_eq` | macro | `c17` | C17 7.9 |
| `iso646.h` | `bitand` | macro | `c17` | C17 7.9 |
| `iso646.h` | `bitor` | macro | `c17` | C17 7.9 |
| `iso646.h` | `compl` | macro | `c17` | C17 7.9 |
| `iso646.h` | `not` | macro | `c17` | C17 7.9 |
| `iso646.h` | `not_eq` | macro | `c17` | C17 7.9 |
| `iso646.h` | `or` | macro | `c17` | C17 7.9 |
| `iso646.h` | `or_eq` | macro | `c17` | C17 7.9 |
| `iso646.h` | `xor` | macro | `c17` | C17 7.9 |
| `iso646.h` | `xor_eq` | macro | `c17` | C17 7.9 |
| `stdalign.h` | `__alignas_is_defined` | macro | `c17` | C17 7.15 |
| `stdalign.h` | `__alignof_is_defined` | macro | `c17` | C17 7.15 |
| `stdalign.h` | `alignas` | macro | `c17` | C17 7.15 |
| `stdalign.h` | `alignof` | macro | `c17` | C17 7.15 |
| `stdio.h` | `L_tmpnam` | macro | `c17` | C17 7.21.1 |
| `stdio.h` | `tmpnam` | function | `c17` | C17 7.21.4.4 |

## Open C23 delta items (package 803)

| Header | Name | Kind | Profile | Section / notes |
| --- | --- | --- | --- | --- |
| `fenv.h` | `__STDC_VERSION_FENV_H__` | function | `c23` | C23 7.6 |
| `fenv.h` | `fesetexcept` | function | `c23` | C23 7.6 |
| `fenv.h` | `fetestexceptflag` | function | `c23` | C23 7.6 |
| `float.h` | `DBL_NORM_MAX` | macro | `c23` | C23 5.2.4 |
| `float.h` | `DBL_SNAN` | macro | `c23` | C23 5.2.4 |
| `float.h` | `FLT_NORM_MAX` | macro | `c23` | C23 5.2.4 |
| `float.h` | `FLT_SNAN` | macro | `c23` | C23 5.2.4 |
| `float.h` | `LDBL_NORM_MAX` | macro | `c23` | C23 5.2.4 |
| `float.h` | `LDBL_SNAN` | macro | `c23` | C23 5.2.4 |
| `float.h` | `__STDC_VERSION_FLOAT_H__` | macro | `c23` | C23 5.2.4 |
| `inttypes.h` | `PRIB16` | macro | `c23` | C23 7.8.1 |
| `inttypes.h` | `PRIB32` | macro | `c23` | C23 7.8.1 |
| `inttypes.h` | `PRIB64` | macro | `c23` | C23 7.8.1 |
| `inttypes.h` | `PRIB8` | macro | `c23` | C23 7.8.1 |
| `inttypes.h` | `PRIb16` | macro | `c23` | C23 7.8.1 |
| `inttypes.h` | `PRIb32` | macro | `c23` | C23 7.8.1 |
| `inttypes.h` | `PRIb64` | macro | `c23` | C23 7.8.1 |
| `inttypes.h` | `PRIb8` | macro | `c23` | C23 7.8.1 |
| `inttypes.h` | `SCNb16` | macro | `c23` | C23 7.8.1 |
| `inttypes.h` | `SCNb32` | macro | `c23` | C23 7.8.1 |
| `inttypes.h` | `SCNb64` | macro | `c23` | C23 7.8.1 |
| `inttypes.h` | `SCNb8` | macro | `c23` | C23 7.8.1 |
| `limits.h` | `BOOL_WIDTH` | macro | `c23` | C23 5.2.4 |
| `limits.h` | `CHAR_WIDTH` | macro | `c23` | C23 5.2.4 |
| `limits.h` | `INT_WIDTH` | macro | `c23` | C23 5.2.4 |
| `limits.h` | `LLONG_WIDTH` | macro | `c23` | C23 5.2.4 |
| `limits.h` | `LONG_WIDTH` | macro | `c23` | C23 5.2.4 |
| `limits.h` | `SCHAR_WIDTH` | macro | `c23` | C23 5.2.4 |
| `limits.h` | `SHRT_WIDTH` | macro | `c23` | C23 5.2.4 |
| `limits.h` | `UCHAR_WIDTH` | macro | `c23` | C23 5.2.4 |
| `limits.h` | `UINT_WIDTH` | macro | `c23` | C23 5.2.4 |
| `limits.h` | `ULLONG_WIDTH` | macro | `c23` | C23 5.2.4 |
| `limits.h` | `ULONG_WIDTH` | macro | `c23` | C23 5.2.4 |
| `limits.h` | `USHRT_WIDTH` | macro | `c23` | C23 5.2.4 |
| `limits.h` | `__STDC_VERSION_LIMITS_H__` | macro | `c23` | C23 5.2.4 |
| `math.h` | `__STDC_VERSION_MATH_H__` | macro | `c23` | C23 7.12 |
| `stdatomic.h` | `ATOMIC_CHAR8_T_LOCK_FREE` | macro | `c23` | C23 7.17 |
| `stdatomic.h` | `__STDC_VERSION_STDATOMIC_H__` | macro | `c23` | C23 7.17 |
| `stdatomic.h` | `atomic_char8_t` | type | `c23` | C23 7.17.6 |
| `stdbit.h` | `__STDC_ENDIAN_BIG__` | macro | `c23` | C23 7.18 |
| `stdbit.h` | `__STDC_ENDIAN_LITTLE__` | macro | `c23` | C23 7.18 |
| `stdbit.h` | `__STDC_ENDIAN_NATIVE__` | macro | `c23` | C23 7.18 |
| `stdbit.h` | `__STDC_VERSION_STDBIT_H__` | macro | `c23` | C23 7.18 |
| `stdbit.h` | `stdc_bit_ceil` | macro | `c23` | C23 7.18 |
| `stdbit.h` | `stdc_bit_floor` | macro | `c23` | C23 7.18 |
| `stdbit.h` | `stdc_bit_width` | macro | `c23` | C23 7.18 |
| `stdbit.h` | `stdc_count_ones` | macro | `c23` | C23 7.18 |
| `stdbit.h` | `stdc_count_zeros` | macro | `c23` | C23 7.18 |
| `stdbit.h` | `stdc_first_leading_one` | macro | `c23` | C23 7.18 |
| `stdbit.h` | `stdc_first_leading_zero` | macro | `c23` | C23 7.18 |
| `stdbit.h` | `stdc_first_trailing_one` | macro | `c23` | C23 7.18 |
| `stdbit.h` | `stdc_first_trailing_zero` | macro | `c23` | C23 7.18 |
| `stdbit.h` | `stdc_has_single_bit` | macro | `c23` | C23 7.18 |
| `stdbit.h` | `stdc_leading_ones` | macro | `c23` | C23 7.18 |
| `stdbit.h` | `stdc_leading_zeros` | macro | `c23` | C23 7.18 |
| `stdbit.h` | `stdc_trailing_ones` | macro | `c23` | C23 7.18 |
| `stdbit.h` | `stdc_trailing_zeros` | macro | `c23` | C23 7.18 |
| `stdckdint.h` | `__STDC_VERSION_STDCKDINT_H__` | macro | `c23` | C23 7.20 |
| `stdckdint.h` | `ckd_add` | macro | `c23` | C23 7.20 |
| `stdckdint.h` | `ckd_mul` | macro | `c23` | C23 7.20 |
| `stdckdint.h` | `ckd_sub` | macro | `c23` | C23 7.20 |
| `stddef.h` | `__STDC_VERSION_STDDEF_H__` | macro | `c23` | C23 7.21 |
| `stddef.h` | `nullptr_t` | type | `c23` | C23 7.21 |
| `stddef.h` | `unreachable` | macro | `c23` | C23 7.21 |
| `stdint.h` | `INT16_WIDTH` | macro | `c23` | C23 7.22 |
| `stdint.h` | `INT32_WIDTH` | macro | `c23` | C23 7.22 |
| `stdint.h` | `INT64_WIDTH` | macro | `c23` | C23 7.22 |
| `stdint.h` | `INT8_WIDTH` | macro | `c23` | C23 7.22 |
| `stdint.h` | `INTMAX_WIDTH` | macro | `c23` | C23 7.22 |
| `stdint.h` | `INTPTR_WIDTH` | macro | `c23` | C23 7.22 |
| `stdint.h` | `PTRDIFF_WIDTH` | macro | `c23` | C23 7.22 |
| `stdint.h` | `SIG_ATOMIC_WIDTH` | macro | `c23` | C23 7.22 |
| `stdint.h` | `SIZE_WIDTH` | macro | `c23` | C23 7.22 |
| `stdint.h` | `UINT16_WIDTH` | macro | `c23` | C23 7.22 |
| `stdint.h` | `UINT32_WIDTH` | macro | `c23` | C23 7.22 |
| `stdint.h` | `UINT64_WIDTH` | macro | `c23` | C23 7.22 |
| `stdint.h` | `UINT8_WIDTH` | macro | `c23` | C23 7.22 |
| `stdint.h` | `UINTMAX_WIDTH` | macro | `c23` | C23 7.22 |
| `stdint.h` | `UINTPTR_WIDTH` | macro | `c23` | C23 7.22 |
| `stdint.h` | `WCHAR_WIDTH` | macro | `c23` | C23 7.22 |
| `stdint.h` | `WINT_WIDTH` | macro | `c23` | C23 7.22 |
| `stdint.h` | `__STDC_VERSION_STDINT_H__` | macro | `c23` | C23 7.22 |
| `stdlib.h` | `__STDC_VERSION_STDLIB_H__` | macro | `c23` | C23 7.24 |
| `stdlib.h` | `free_aligned_sized` | function | `c23` | C23 7.24 |
| `stdlib.h` | `free_sized` | function | `c23` | C23 7.24 |
| `stdlib.h` | `memalignment` | function | `c23` | C23 7.24 |
| `stdlib.h` | `strfromd` | function | `c23` | C23 7.24 |
| `stdlib.h` | `strfromf` | function | `c23` | C23 7.24 |
| `stdlib.h` | `strfroml` | function | `c23` | C23 7.24 |
| `string.h` | `__STDC_VERSION_STRING_H__` | macro | `c23` | C23 7.26 |
| `string.h` | `memset_explicit` | function | `c23` | C23 7.26.6 |
| `time.h` | `TIME_ACTIVE` | macro | `c23` | C23 7.29.1 |
| `time.h` | `TIME_MONOTONIC` | macro | `c23` | C23 7.29.1 |
| `time.h` | `TIME_THREAD_ACTIVE` | macro | `c23` | C23 7.29.1 |
| `time.h` | `__STDC_VERSION_TIME_H__` | macro | `c23` | C23 7.29.1 |
| `time.h` | `timespec_getres` | function | `c23` | C23 7.29.2 |
| `uchar.h` | `__STDC_VERSION_UCHAR_H__` | macro | `c23` | C23 7.30 |
| `wchar.h` | `__STDC_VERSION_WCHAR_H__` | macro | `c23` | C23 7.31 |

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
