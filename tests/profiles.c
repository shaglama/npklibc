#include <stddef.h>
#include <ctype.h>
#include <uchar.h>
#include <wchar.h>
#include <wctype.h>
#include <langinfo.h>
#include <locale.h>
#include <strings.h>
#include <time.h>
#include <signal.h>
#include <setjmp.h>
#include <stdlib.h>
#include <stdio.h>
#include <fcntl.h>
#include <string.h>
#include <limits.h>
#if !defined(_POSIX_C_SOURCE) && !defined(_GNU_SOURCE) && defined(PTHREAD_KEYS_MAX)
#error pthread limits leaked
#endif
#include <pthread.h>
#include <semaphore.h>
#include <aio.h>
#include <mqueue.h>
#include <threads.h>
#include <sys/mman.h>
#include <unistd.h>
#include <sys/time.h>
#include <arpa/inet.h>
#include <poll.h>
#include <sys/epoll.h>
#include <grp.h>
#include <pwd.h>
#include <regex.h>
#include <wordexp.h>
#include <iconv.h>
#include <alloca.h>
#include <paths.h>
#include <getopt.h>
#include <ftw.h>
#include <sys/times.h>
#include <sys/utsname.h>
#include <sys/statvfs.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <sys/resource.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <dirent.h>
_Static_assert(sizeof(struct tms)==32 && sizeof(struct utsname)==390, "times and utsname layout");
_Static_assert(sizeof(struct statvfs)==112 && offsetof(struct statvfs,f_fsid)==64 &&
               offsetof(struct statvfs,f_flag)==72 && offsetof(struct statvfs,f_namemax)==80, "statvfs layout");
_Static_assert(sizeof(struct option)==32 && offsetof(struct option,has_arg)==8 &&
               offsetof(struct option,flag)==16 && offsetof(struct option,val)==24, "getopt option layout");
_Static_assert(sizeof(struct FTW)==8 && FTW_PHYS==1 && FTW_MOUNT==2 && FTW_CHDIR==4 && FTW_DEPTH==8, "ftw layout");
_Static_assert(P_ALL==0 && P_PID==1 && P_PGID==2 && WEXITED==4 && WSTOPPED==2 && WNOWAIT==0x01000000, "waitid");
_Static_assert(LOCK_SH==1 && LOCK_EX==2 && LOCK_NB==4 && LOCK_UN==8, "flock constants");
_Static_assert(sizeof(_PATH_BSHELL) && sizeof(_PATH_DEVNULL) && sizeof(_PATH_TTY), "paths");
_Static_assert(sizeof(&times) && sizeof(&uname) && sizeof(&statvfs) && sizeof(&fstatvfs) &&
               sizeof(&flock) && sizeof(&ftw) && sizeof(&nftw) && sizeof(&scandir) &&
               sizeof(&alphasort) && sizeof(&getopt_long) && sizeof(&getopt_long_only) &&
               sizeof(&waitid) && sizeof(&getpriority) && sizeof(&setpriority) &&
               sizeof(&tcgetpgrp) && sizeof(&tcsetpgrp) && sizeof(&tcgetsid) &&
               sizeof(&gethostname) && sizeof(&ttyname) && sizeof(&ttyname_r) &&
               sizeof(&getlogin) && sizeof(&getlogin_r) && sizeof(&pathconf) && sizeof(&fpathconf) &&
               sizeof(&confstr) && sizeof(&sync) && sizeof(&nice) && sizeof(&lockf) &&
               sizeof(&posix_fadvise) && sizeof(&posix_fallocate) && sizeof(&msync) &&
               sizeof(&mlock) && sizeof(&munlock) && sizeof(&mlockall) && sizeof(&munlockall) &&
               sizeof(&posix_madvise), "POSIX utilities");
_Static_assert(sizeof(regmatch_t)==16 && sizeof(regex_t)==32 && sizeof(wordexp_t)==24, "Unix text layout");
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE) || _POSIX_C_SOURCE >= 199506L || _XOPEN_SOURCE >= 500
_Static_assert(sizeof(&getgrnam_r) && sizeof(&getpwuid_r), "reentrant lookup");
#else
int getgrnam_r, getpwuid_r;
#endif
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE) || _XOPEN_SOURCE >= 500
_Static_assert(sizeof(&getpwent) && sizeof(&endgrent), "account enumeration");
#else
int getpwent, endgrent;
#endif
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE) || defined(_BSD_SOURCE)
_Static_assert(REG_STARTEND && sizeof(&getgrouplist) && sizeof(&setgroups), "extension profile");
#else
int REG_STARTEND, getgrouplist, setgroups;
#endif
#ifdef _GNU_SOURCE
_Static_assert(sizeof(&getgrent_r) && sizeof(&fgetpwent_r), "GNU enumeration");
#else
int getgrent_r, fgetpwent_r;
#endif
#if defined(_GNU_SOURCE) || _POSIX_C_SOURCE >= 202405L || _XOPEN_SOURCE >= 800
_Static_assert(sizeof(&accept4) && sizeof(&ppoll), "extended socket and poll interfaces");
#else
int accept4, ppoll;
#endif
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE)
_Static_assert(sizeof(&inet_aton) && sizeof(&inet_network) && sizeof(&inet_makeaddr), "legacy IPv4");
#else
int inet_aton, inet_network, inet_makeaddr, inet_netof, inet_lnaof;
#endif

_Static_assert(sizeof(struct __npk_cleanup)==24 && offsetof(struct __npk_cleanup,__routine)==8 &&
               offsetof(struct __npk_cleanup,__argument)==16, "cleanup layout");
_Static_assert(sizeof(&pthread_cancel) && sizeof(&pthread_setcanceltype) && sizeof(&pthread_setcancelstate) &&
               sizeof(&pthread_testcancel) && sizeof(&pthread_atfork), "cancellation and fork");
#if defined(_GNU_SOURCE) || _POSIX_C_SOURCE >= 199506L || _XOPEN_SOURCE >= 500
_Static_assert(sizeof(&pthread_kill) && sizeof(&pthread_sigmask), "thread signals");
#else
int pthread_kill, pthread_sigmask;
#endif
_Static_assert(sizeof(pthread_once_t)==4 && sizeof(pthread_mutexattr_t)==4 &&
               sizeof(pthread_condattr_t)==4, "synchronization attributes");
_Static_assert(sizeof(pthread_mutex_t)==40 && _Alignof(pthread_mutex_t)==8 &&
               offsetof(pthread_mutex_t,__kind)==8 && offsetof(pthread_mutex_t,__prev)==16 &&
               offsetof(pthread_mutex_t,__error)==32,
               "mutex layout");
_Static_assert(sizeof(pthread_cond_t)==32 && _Alignof(pthread_cond_t)==8, "condition layout");
#if defined(_GNU_SOURCE) || defined(_POSIX_C_SOURCE)
_Static_assert(SEM_VALUE_MAX==INT_MAX, "semaphore limit");
_Static_assert(MQ_PRIO_MAX==32768 && AIO_LISTIO_MAX<=AIO_MAX, "IPC limits");
_Static_assert(sizeof(struct sigevent)==64 && sizeof(struct mq_attr)==64, "kernel events and queues");
_Static_assert(sizeof(siginfo_t)==128 && offsetof(siginfo_t,si_value)==24, "signal payload");
_Static_assert(sizeof(struct aiocb)==144 && offsetof(struct aiocb,aio_sigevent)==32 &&
               offsetof(struct aiocb,aio_offset)==96 && offsetof(struct aiocb,__status)==104,
               "asynchronous request");
_Static_assert(sizeof(&sem_open) && sizeof(&mq_notify) && sizeof(&aio_suspend) &&
               sizeof(&shm_open) && sizeof(&pthread_getschedparam), "IPC and scheduler");
#ifdef _GNU_SOURCE
_Static_assert(sizeof(cpu_set_t)==128 && CPU_SETSIZE==1024 && sizeof(&sched_getaffinity), "CPU mask");
#elif defined(CPU_SETSIZE)
#error GNU CPU masks leaked
#endif
#elif defined(SEM_VALUE_MAX)
#error SEM_VALUE_MAX leaked
#endif
#if defined(_GNU_SOURCE) || _POSIX_C_SOURCE >= 202405L || _XOPEN_SOURCE >= 800
_Static_assert(sizeof(&pthread_rwlock_clockrdlock) && sizeof(&pthread_rwlock_clockwrlock) &&
               sizeof(&sem_clockwait), "explicit lock and semaphore clocks");
_Static_assert(sizeof(&pthread_mutex_clocklock) && sizeof(&pthread_cond_clockwait), "explicit clocks");
#else
int pthread_mutex_clocklock, pthread_cond_clockwait;
int pthread_rwlock_clockrdlock, pthread_rwlock_clockwrlock, sem_clockwait;
#endif
#if !defined(_GNU_SOURCE) && !defined(_POSIX_C_SOURCE) && !defined(_XOPEN_SOURCE)
int pthread_condattr_getclock, pthread_condattr_setclock;
#endif

/* These incompatible declarations should only compile when names are hidden. */
#ifndef _GNU_SOURCE
int pthread_getattr_np;
int mempcpy, memrchr, wait3, wait4, vfork, madvise, ffs, siginterrupt, posix_openpt, grantpt, unlockpt, ptsname;
#ifdef MADV_NORMAL
#error MADV_NORMAL leaked
#endif
#ifdef PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP
#error GNU mutex initializer leaked
#endif
int timegm, strptime, execvpe;
int wcstol_l, wcstoll_l, wcstoul_l, wcstoull_l, wcstof_l, wcstod_l, wcstold_l;
int wmempcpy, wcschrnul, wcswcs;
#if __STDC_VERSION__ < 202311L
int char8_t, c8rtomb, mbrtoc8;
#endif
int strptime_l, strtol_l, strtoul_l, strtoll_l, strtoull_l, strtof_l, strtod_l, strtold_l;
#ifdef NL_LOCALE_NAME
#error GNU locale names leaked
#endif
int clearenv, getpagesize, putenv;
#if _POSIX_C_SOURCE >= 202405L
_Static_assert(sizeof(&asprintf) && sizeof(&vasprintf) && sizeof(&pipe2) && sizeof(&dup3) &&
               sizeof(&strchrnul) && sizeof(&ptsname_r) && sizeof(&mkostemp),
               "POSIX 2024 extensions");
_Static_assert(MAP_ANONYMOUS == 32, "POSIX 2024 anonymous mappings");
#else
int asprintf, vasprintf, pipe2, dup3, strchrnul, ptsname_r, mkostemp;
#ifdef MAP_ANONYMOUS
#error anonymous mapping leaked
#endif
#endif
#else
_Static_assert(sizeof(&mempcpy) && sizeof(&memrchr) && sizeof(&strchrnul) && sizeof(&ffs) &&
               sizeof(&wait3) && sizeof(&wait4) && sizeof(&vfork) && sizeof(&madvise) &&
               sizeof(&siginterrupt) && sizeof(&posix_openpt) && sizeof(&grantpt) &&
               sizeof(&unlockpt) && sizeof(&ptsname) && sizeof(&ptsname_r), "GNU POSIX utilities");
_Static_assert(offsetof(struct utsname, domainname) == 325 && MADV_NORMAL == 0 && _NSIG == 65, "GNU utsname and madvise");
_Static_assert(sizeof(&pthread_getattr_np) && sizeof(pthread_attr_t)==40, "thread attributes");
_Static_assert(sizeof(char8_t)==1 && sizeof(&c8rtomb) && sizeof(&mbrtoc8), "UTF-8 units");
_Static_assert(sizeof(&wcwidth) && sizeof(&wmempcpy) && sizeof(&wcschrnul), "wide extensions");
_Static_assert(sizeof(&wcstol_l) && sizeof(&wcstold_l), "wide numeric locale calls");
_Static_assert(sizeof(&strptime_l) && sizeof(&strtod_l) && sizeof(&strtoul_l), "GNU locale calls");
_Static_assert(sizeof(&asprintf) && sizeof(&vasprintf), "allocated formatting");
_Static_assert(MAP_ANONYMOUS == 32, "Linux mapping flag");
_Static_assert(sizeof(&clearenv) && sizeof(&getpagesize) && sizeof(&putenv), "extensions");
#endif

#if !defined(_GNU_SOURCE) && !defined(_POSIX_C_SOURCE)
int flockfile, ftrylockfile, funlockfile, getc_unlocked, getchar_unlocked, putc_unlocked, putchar_unlocked;
int open_wmemstream, wcsftime_l;
int mbsnrtowcs, wcsnrtombs, wcsdup, wcsnlen, wcpcpy, wcpncpy, wcscasecmp, wcsncasecmp;
int iswalpha_l, wctype_l, towlower_l, towctrans_l, wcscoll_l, wcsxfrm_l;
int locale_t, newlocale, duplocale, freelocale, uselocale, nl_langinfo_l, getlocalename_l;
int strcoll_l, strxfrm_l, strcasecmp_l, strncasecmp_l, strerror_l, strftime_l, isalpha_l, toupper_l;
#if defined(LC_ALL_MASK) || defined(LC_MESSAGES) || defined(LC_GLOBAL_LOCALE)
#error POSIX locale names leaked
#endif
int dprintf, vdprintf, strerror_r, popen, pclose, sigaction, sigprocmask, localtime_r, clock_gettime;
int stpcpy, stpncpy, strsignal, memccpy, ctermid, killpg, sigwait, sigwaitinfo, sigtimedwait, psignal;
#if defined(NSIG) || defined(L_ctermid)
#error POSIX signal or ctermid macro leaked
#endif
int fdopen, fileno, getdelim, getline, fmemopen, open_memstream, mkstemp, mkdtemp;
int setenv, unsetenv, posix_memalign, strdup, strndup, strnlen, strtok_r;
#ifdef SSIZE_MAX
#error POSIX limit leaked
#endif
#else
_Static_assert(NSIG == 65 && L_ctermid == 9, "POSIX signal and ctermid macros");
_Static_assert(sizeof(&stpcpy) && sizeof(&stpncpy) && sizeof(&strsignal) && sizeof(&memccpy) &&
               sizeof(&ctermid) && sizeof(&killpg) && sizeof(&sigwait) &&
               sizeof(&sigwaitinfo) && sizeof(&sigtimedwait) && sizeof(&psignal), "POSIX 2008 utilities");
_Static_assert(sizeof(&flockfile) && sizeof(&ftrylockfile) && sizeof(&funlockfile), "stream locks");
_Static_assert(sizeof(&getc_unlocked) && sizeof(&getchar_unlocked) && sizeof(&putc_unlocked) && sizeof(&putchar_unlocked), "unlocked I/O");
_Static_assert(sizeof(&wcsftime_l) && sizeof(&wcsdup) && sizeof(&mbsnrtowcs) && sizeof(&wcsnrtombs), "POSIX wide strings");
_Static_assert(sizeof(&iswalpha_l) && sizeof(&towctrans_l) && sizeof(&wcscoll_l), "wide locale calls");
_Static_assert(sizeof(locale_t)==8 && sizeof(&uselocale) && sizeof(&newlocale), "locale objects");
_Static_assert(sizeof(&strcoll_l) && sizeof(&strftime_l) && sizeof(&isalpha_l), "locale operations");
_Static_assert(sizeof(&dprintf) && sizeof(&vdprintf), "descriptor formatting");
_Static_assert(sizeof(&fdopen) && sizeof(&fileno) && sizeof(&getline) && sizeof(&getdelim), "stream I/O");
_Static_assert(sizeof(&fmemopen) && sizeof(&open_memstream) && sizeof(&open_wmemstream), "memory streams");
_Static_assert(SSIZE_MAX == LONG_MAX, "LP64");
_Static_assert(sizeof(&setenv) && sizeof(&unsetenv) && sizeof(&posix_memalign), "POSIX allocation");
_Static_assert(sizeof(&strdup) && sizeof(&strndup) && sizeof(&strnlen) && sizeof(&strtok_r), "POSIX strings");
#endif
