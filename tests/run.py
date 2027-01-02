#!/usr/bin/env python3
"""Check the libc artifacts, entry path and observable C behavior."""
from itertools import product
from pathlib import Path
import re
import resource
import signal
import subprocess
import sys
import tempfile
import pixels
import programs
import system_programs
import file_programs
import floating
import trans_oracle
import advanced
import bessel
import locale_checks
import wide_checks
import lua_checks
import tls_checks
import pie_checks
import loader_checks
import loader_edges
import binding_checks
import module_checks
import unix_checks
import ipc_checks
import shell_checks
import profile_checks
import install_checks
import release_checks
import abi_feasibility
import thread_checks
import network_checks
import message_checks
import resolver_checks
import names_checks
import rule_checks
import cxx_checks
import own_names
import header_checks
import sqlite_checks
from cc import compile_c, LOCAL, WARNINGS

PUBLIC = """
mempcpy memccpy memrchr stpcpy stpncpy strchrnul strverscmp ffs ffsl ffsll swab strsignal psignal
htobe16 be16toh htobe32 be32toh htobe64 be64toh htole16 le16toh htole32 le32toh htole64 le64toh
posix_close posix_devctl mknod mknodat prlimit prlimit64 sigqueue sockatmark
if_nametoindex if_indextoname if_nameindex if_freenameindex
ftok msgget msgsnd msgrcv msgctl semget semop semtimedop semctl __npk_semctl shmget shmat shmdt shmctl
insque remque lfind lsearch hcreate hdestroy hsearch tsearch tfind tdelete twalk tdestroy
openlog syslog vsyslog closelog setlogmask __npk_log_time __npk_log_path __npk_console_path fmtmsg strfmon strfmon_l
gettext dgettext dcgettext ngettext dngettext dcngettext gettext_l dgettext_l dcgettext_l ngettext_l dngettext_l dcngettext_l textdomain bindtextdomain bind_textdomain_codeset
catopen catgets catclose setutxent endutxent getutxent getutxid getutxline pututxline
getprotobyname getprotobynumber getprotoent setprotoent endprotoent __npk_proto_path
getnetbyname getnetbyaddr getnetent setnetent endnetent __npk_net_path
dladdr dlinfo optreset
j0 j1 jn y0 y1 yn signgam sincos sincosf sincosl
bcmp bcopy bzero index rindex isascii toascii usleep ualarm setpgrp
posix_spawn_file_actions_addchdir posix_spawn_file_actions_addfchdir
posix_spawn_file_actions_addchdir_np posix_spawn_file_actions_addfchdir_np
open64 openat64 creat64 stat64 lstat64 fstat64 fstatat64 lseek64 truncate64 ftruncate64 lockf64
posix_fadvise64 posix_fallocate64 mmap64 getrlimit64 setrlimit64 statvfs64 fstatvfs64
fopen64 freopen64 tmpfile64 fseeko64 ftello64 fgetpos64 fsetpos64
readdir64 scandir64 alphasort64 versionsort versionsort64 glob64 globfree64
times uname gethostname wait3 wait4 waitid vfork killpg siginterrupt sigwait sigwaitinfo sigtimedwait
getpriority setpriority nice tcgetpgrp tcsetpgrp tcgetsid ttyname ttyname_r ctermid getlogin getlogin_r
posix_openpt grantpt unlockpt ptsname ptsname_r
flock lockf sync statvfs fstatvfs pathconf fpathconf confstr
posix_fadvise posix_fallocate msync mlock munlock mlockall munlockall posix_madvise madvise
scandir alphasort ftw nftw getopt_long getopt_long_only
ioctl __npk_ioctl mremap __npk_mremap utime utimes
getpwuid_r getpwuid getpwnam_r getpwnam setpwent endpwent getpwent_r getpwent fgetpwent_r fgetpwent putpwent
getgrgid_r getgrgid getgrnam_r getgrnam setgrent endgrent getgrent_r getgrent fgetgrent_r fgetgrent putgrent
__npk_passwd_path __npk_group_path __npk_account_hook getgrouplist setgroups initgroups
iconv_open iconv iconv_close
regcomp regexec regerror regfree wordexp wordfree
getaddrinfo freeaddrinfo getnameinfo gai_strerror __npk_dbpaths
gethostbyname gethostbyname2 gethostbyaddr __h_errno_location hstrerror getservbyname getservbyport
sethostent gethostent endhostent setservent getservent endservent
pread pwrite readv writev preadv pwritev preadv2 pwritev2 pread64 pwrite64 preadv64 pwritev64 preadv64v2 pwritev64v2
sendmsg recvmsg sendmmsg recvmmsg
htons ntohs htonl ntohl in6addr_any in6addr_loopback inet_pton inet_ntop
inet_addr inet_aton inet_ntoa inet_network inet_makeaddr inet_netof inet_lnaof
socket socketpair bind connect listen accept accept4 getsockname getpeername getsockopt setsockopt shutdown
recv send recvfrom sendto poll ppoll select pselect epoll_create epoll_create1 epoll_ctl epoll_wait epoll_pwait epoll_pwait2
pthread_atfork pthread_cancel pthread_setcancelstate pthread_setcanceltype pthread_testcancel pthread_kill pthread_sigmask
__npk_cleanup_push __npk_cleanup_pop __npk_library_lock __npk_library_unlock __npk_shared __npk_fork_snapshot
pthread_barrierattr_init pthread_barrierattr_destroy pthread_barrierattr_setpshared pthread_barrierattr_getpshared
pthread_barrier_init pthread_barrier_wait pthread_barrier_destroy
pthread_spin_init pthread_spin_destroy pthread_spin_lock pthread_spin_trylock pthread_spin_unlock
pthread_rwlockattr_init pthread_rwlockattr_destroy pthread_rwlockattr_getpshared pthread_rwlockattr_setpshared
pthread_rwlock_init pthread_rwlock_destroy pthread_rwlock_rdlock pthread_rwlock_wrlock pthread_rwlock_unlock
pthread_rwlock_tryrdlock pthread_rwlock_trywrlock pthread_rwlock_timedrdlock pthread_rwlock_timedwrlock
pthread_rwlock_clockrdlock pthread_rwlock_clockwrlock sched_yield
sem_open sem_close sem_unlink shm_open shm_unlink
aio_read aio_write aio_fsync aio_cancel aio_suspend aio_error aio_return lio_listio
sched_setparam sched_getparam sched_setscheduler sched_getscheduler sched_get_priority_max
sched_get_priority_min sched_rr_get_interval sched_setaffinity sched_getaffinity
pthread_getschedparam pthread_setschedparam pthread_setschedprio pthread_getaffinity_np pthread_setaffinity_np
mq_open mq_unlink mq_notify mq_close mq_getattr mq_setattr mq_send mq_timedsend mq_receive mq_timedreceive
sem_init sem_destroy sem_post sem_getvalue sem_trywait sem_wait sem_timedwait sem_clockwait
thrd_create thrd_join thrd_detach thrd_current thrd_equal thrd_sleep thrd_yield thrd_exit call_once
cnd_init cnd_destroy cnd_signal cnd_broadcast cnd_wait cnd_timedwait tss_create tss_set tss_get tss_delete
mtx_init mtx_destroy mtx_lock mtx_timedlock mtx_trylock mtx_unlock
atomic_thread_fence atomic_signal_fence atomic_flag_test_and_set atomic_flag_test_and_set_explicit
atomic_flag_clear atomic_flag_clear_explicit
__atomic_is_lock_free __atomic_load __atomic_store __atomic_exchange __atomic_compare_exchange
__atomic_load_16 __atomic_store_16 __atomic_exchange_16 __atomic_compare_exchange_16
pthread_mutexattr_init pthread_mutexattr_destroy pthread_mutexattr_gettype pthread_mutexattr_settype
pthread_mutexattr_getrobust pthread_mutexattr_setrobust pthread_mutexattr_getprotocol pthread_mutexattr_setprotocol
pthread_mutexattr_getpshared pthread_mutexattr_setpshared pthread_once
pthread_mutex_init pthread_mutex_destroy pthread_mutex_lock pthread_mutex_trylock pthread_mutex_timedlock
pthread_mutex_clocklock pthread_mutex_consistent pthread_mutex_unlock
pthread_condattr_init pthread_condattr_destroy pthread_condattr_getclock pthread_condattr_setclock
pthread_condattr_getpshared pthread_condattr_setpshared pthread_cond_init pthread_cond_destroy
pthread_cond_wait pthread_cond_timedwait pthread_cond_clockwait pthread_cond_signal pthread_cond_broadcast
pthread_create pthread_join pthread_detach pthread_exit pthread_self pthread_equal pthread_getattr_np
pthread_key_create pthread_key_delete pthread_getspecific pthread_setspecific
pthread_attr_init pthread_attr_destroy pthread_attr_getstack pthread_attr_setstack
pthread_attr_getstacksize pthread_attr_setstacksize pthread_attr_getguardsize pthread_attr_setguardsize
pthread_attr_getscope pthread_attr_setscope pthread_attr_getdetachstate pthread_attr_setdetachstate
pthread_attr_getinheritsched pthread_attr_setinheritsched pthread_attr_getschedparam pthread_attr_setschedparam
pthread_attr_getschedpolicy pthread_attr_setschedpolicy
__npk_launch __npk_start __npk_end __npk_vfork __npk_vfork_child
__stack_chk_fail __stack_chk_fail_local __cxa_atexit __cxa_thread_atexit __cxa_thread_atexit_impl
dlopen dlsym dlclose dlerror __npk_dl_pin
__tls_get_addr __npk_lifecycle __npk_tls_init __npk_tls_create __npk_tls_release __npk_tls_dtors
flockfile ftrylockfile funlockfile getc_unlocked getchar_unlocked putc_unlocked putchar_unlocked
wprintf fwprintf swprintf vwprintf vfwprintf vswprintf
wscanf fwscanf swscanf vwscanf vfwscanf vswscanf
wcstol wcstoll wcstoul wcstoull wcstoimax wcstoumax wcstof wcstod wcstold
wcstol_l wcstoll_l wcstoul_l wcstoull_l wcstof_l wcstod_l wcstold_l wcsftime wcsftime_l
__npk_binary_wcstol __npk_binary_wcstoul __npk_binary_wcstoll __npk_binary_wcstoull
__npk_binary_wcstoimax __npk_binary_wcstoumax
fwide fgetwc getwc getwchar fgetws ungetwc fputwc putwc putwchar fputws open_wmemstream
iswalnum iswalpha iswblank iswcntrl iswdigit iswgraph iswlower iswprint
iswpunct iswspace iswupper iswxdigit wctype iswctype wctrans towctrans
towlower towupper wcscasecmp wcsncasecmp iswalnum_l iswalpha_l iswblank_l
iswcntrl_l iswdigit_l iswgraph_l iswlower_l iswprint_l iswpunct_l
iswspace_l iswupper_l iswxdigit_l wctype_l iswctype_l wctrans_l towctrans_l
towlower_l towupper_l wcscasecmp_l wcsncasecmp_l wcwidth wcswidth
wmemcpy wmempcpy wmemmove wmemset wmemchr wmemcmp wcsnlen wcslen wcsdup
wcpcpy wcscpy wcpncpy wcsncpy wcsncat wcscat wcsncmp wcscmp wcscoll wcscoll_l
wcsxfrm wcsxfrm_l wcschrnul wcschr wcsrchr wcsspn wcscspn wcspbrk wcstok wcsstr wcswcs
btowc wctob mbsinit mbrlen mbrtowc wcrtomb mbrtoc8 mbrtoc16 mbrtoc32 c8rtomb c16rtomb c32rtomb
mblen mbtowc wctomb mbstowcs wcstombs mbsrtowcs wcsrtombs mbsnrtowcs wcsnrtombs
setlocale localeconv __npk_mb_cur_max newlocale duplocale freelocale uselocale getlocalename_l __npk_locale_name
nl_langinfo nl_langinfo_l strcoll strxfrm strcoll_l strxfrm_l strerror_l
strcasecmp_l strncasecmp_l strftime_l strptime_l
strtol_l strtoul_l strtoll_l strtoull_l strtof_l strtod_l strtold_l
isalnum_l isalpha_l isblank_l iscntrl_l isdigit_l isgraph_l islower_l isprint_l
ispunct_l isspace_l isupper_l isxdigit_l tolower_l toupper_l
isatty tcsetattr cfmakeraw cfgetospeed cfgetispeed cfsetispeed cfsetospeed sysconf
getuid geteuid getgid getegid getgroups setuid setgid seteuid setegid
getpgrp getpgid setpgid getsid setsid getrlimit setrlimit getrusage tcgetattr
tcdrain tcflow tcflush tcsendbreak
posix_spawn posix_spawnp posix_spawn_file_actions_init posix_spawn_file_actions_destroy
posix_spawn_file_actions_addclose posix_spawn_file_actions_adddup2
posix_spawn_file_actions_addopen posix_spawnattr_init posix_spawnattr_destroy
posix_spawnattr_getflags posix_spawnattr_setflags
posix_spawnattr_getpgroup posix_spawnattr_setpgroup
posix_spawnattr_getsigmask posix_spawnattr_setsigmask
posix_spawnattr_getsigdefault posix_spawnattr_setsigdefault
popen pclose
execv execvp execvpe execl execlp execle system
sigemptyset sigfillset sigaddset sigdelset sigismember raise sigaction signal setjmp
_setjmp sigsetjmp longjmp _longjmp siglongjmp
sigprocmask sigpending sigsuspend sigaltstack kill pause getpid getppid fork
execve waitpid wait
asctime_r asctime ctime_r ctime strftime strptime
gmtime gmtime_r timegm tzset localtime localtime_r mktime
clock_nanosleep sleep timespec_get timespec_getres clock difftime
time clock_gettime clock_getres nanosleep gettimeofday getitimer setitimer alarm
glob globfree
getopt fnmatch strcasecmp strncasecmp optarg optind opterr optopt
opendir fdopendir closedir readdir rewinddir telldir seekdir dirfd getcwd
realpath basename dirname
fchmodat
chdir fchdir mkdirat link linkat symlinkat readlink readlinkat chmod
fchmod chown fchown lchown fchownat utimensat futimens faccessat mkfifo
mkfifoat fsync fdatasync
memcpy memmove memset memset_explicit memchr memcmp strlen strnlen strcmp strncmp strchr strrchr strcpy strncpy
isalnum isalpha isblank iscntrl isdigit isgraph islower isprint ispunct isspace isupper isxdigit
abs labs llabs imaxabs div ldiv lldiv imaxdiv qsort bsearch rand srand
__npk_assert_fail abort at_quick_exit atexit exit quick_exit
atoi atol atoll strtold strtod strtof strfromf strfromd strfroml atof strtol strtoul strtoll strtoull strtoimax strtoumax
__npk_binary_long __npk_binary_ulong __npk_binary_strtoll __npk_binary_strtoull
__npk_binary_strtoimax __npk_binary_strtoumax
getenv setenv putenv unsetenv clearenv
strdup strndup strcat strncat strspn strcspn strpbrk strtok strtok_r strstr
malloc calloc realloc free free_sized free_aligned_sized memalignment aligned_alloc posix_memalign __npk_tcache_flush
perror strerror strerror_r __xpg_strerror_r
scanf fscanf sscanf vscanf vfscanf vsscanf
__npk_c23_scanf __npk_c23_fscanf __npk_c23_sscanf __npk_c23_vscanf __npk_c23_vfscanf __npk_c23_vsscanf
__npk_c23_wscanf __npk_c23_fwscanf __npk_c23_swscanf __npk_c23_vwscanf __npk_c23_vfwscanf __npk_c23_vswscanf
printf fprintf snprintf sprintf dprintf asprintf vprintf vfprintf vsnprintf vsprintf vdprintf vasprintf
tmpfile tmpnam getline getdelim open_memstream fmemopen
stdin stdout stderr fopen fdopen freopen fileno fclose fflush setbuf setvbuf fread fwrite
fgetc getc getchar ungetc fgets fputc putc putchar fputs puts feof ferror clearerr ftell ftello
fseek fseeko fgetpos fsetpos rewind
mkstemp mkostemp mkdtemp remove
open openat fcntl __npk_openat creat __npk_fcntl lseek dup dup2 dup3 pipe pipe2 access stat lstat fstat fstatat umask mkdir rmdir symlink truncate ftruncate unlink unlinkat rename renameat
tolower toupper read write close mmap mprotect munmap _exit _Exit __errno_location
""".split()
PUBLIC.extend("""
a64l l64a drand48 erand48 lrand48 nrand48 mrand48 jrand48 srand48 seed48 lcong48 random srandom initstate setstate
rand_r qsort_r reallocarray getsubopt secure_getenv memmem strlcpy strlcat wcslcpy wcslcat
_Fork fexecve getentropy gethostid getresuid getresgid setresuid setresgid setreuid setregid tcgetwinsize tcsetwinsize
posix_getdents readdir_r psiginfo sig2str str2sig
posix_spawnattr_getschedparam posix_spawnattr_getschedpolicy posix_spawnattr_setschedparam posix_spawnattr_setschedpolicy
timer_create timer_delete timer_gettime timer_settime timer_getoverrun clock_settime clock_getcpuclockid pthread_getcpuclockid
daylight timezone tzname getdate getdate_err
__npk_format_locale __npk_identity_change __npk_identity_signal
""".split())
PUBLIC.extend("""
fegetround fesetround __npk_rounds feclearexcept fetestexcept feraiseexcept fesetexcept fetestexceptflag fegetexceptflag
fesetexceptflag fegetenv feholdexcept fesetenv feupdateenv
""".split())
for op in """leading_zeros leading_ones trailing_zeros trailing_ones
first_leading_zero first_leading_one first_trailing_zero first_trailing_one
count_zeros count_ones has_single_bit bit_width bit_floor bit_ceil""".split():
    PUBLIC.extend([f"stdc_{op}_{sfx}" for sfx in ("uc", "us", "ui", "ul", "ull")])
for name in """fabs copysign sqrt ceil floor trunc round rint nearbyint lrint llrint
lround llround modf frexp ldexp scalbn scalbln ilogb logb
nextafter nexttoward fmin fmax fdim fmod remainder nan
exp exp2 expm1 log log2 log10 log1p pow cbrt hypot sin cos tan asin acos atan atan2
sinh cosh tanh asinh acosh atanh erf erfc tgamma lgamma fma remquo
cabs carg creal cimag conj cproj csqrt cexp clog cpow csin ccos ctan csinh ccosh ctanh casin cacos catan casinh cacosh catanh""".split():
    PUBLIC.extend([name, name+"f", name+"l"])
FLOOR = "__npk_cancel_signal __npk_cpu_caps npk_handlers npk_deliver npk_restore npk_raise __morestack __morestack_non_split npk_sys6 npk_trap npk_chain_reset".split()


def require(condition, message):
    if not condition:
        sys.exit(message)


def output(*cmd):
    return subprocess.check_output(cmd, text=True)


def symbols(path, flag):
    """Skip the private twins. tests/own_names.py checks them."""
    names = [line.split()[0] for line in output("nm", "-P", "-g", flag, path).splitlines()
             if line and not line.endswith(":")]
    return [name for name in names if not name.startswith(own_names.PREFIX)]


def artifacts(root):
    startup = ["__dso_handle", "__npk_fini", "__npk_secure", "__npk_signal_frame", "__npk_vdso", "_start", "environ", "getpagesize"]
    for archive, entry, extra in (("libc.a", "crt1.o", []), ("libc-pie.a", "rcrt1.o", ["__npk_relocate"])):
        exported = symbols(root / archive, "--defined-only")
        require(sorted(exported) == sorted(PUBLIC + FLOOR + extra), f"{root / archive} unexpected exports")
        require(sorted(symbols(root / entry, "--defined-only")) == startup, f"{entry} unexpected startup symbols")
    imports = symbols(root / "pic/relocate.o", "--undefined-only")
    require(set(imports) <= {"npk_sys6", "__morestack", "npk_chain_reset", "npk_raise", "npk_trap"},
            f"unexpected relocation bootstrap calls {imports}")
    for unit in ("bytes", "ctype", "io", "net", "strings", "core", "language", "numbers", "util", "finish", "pthreads", "thread_entry", "math", "real_input", "trans", "advanced"):
        refs = symbols(root / (unit + ".o"), "--undefined-only")
        if unit != "thread_entry":
            refs += symbols(root / "pic" / (unit + ".o"), "--undefined-only")
        allowed = set(FLOOR + ["__errno_location"])
        if unit in ("math", "real_input", "core", "language", "trans", "advanced"):
            allowed.update(["fegetround", "feraiseexcept"])
        if unit in ("core", "language", "finish"):
            allowed.update(["__npk_shared", "__npk_library_lock", "__npk_library_unlock"])
        if unit in ("core", "io", "net"):
            allowed.add("pthread_testcancel")
        if unit == "core":
            allowed.update(["__npk_mb_cur_max", "pthread_exit", "__npk_vfork", "__npk_format_locale", "__npk_locale_name", "__npk_log_time",
                            "__npk_secure", "__npk_signal_frame", "setgroups"])
        if unit == "advanced":
            allowed.update(name+s for name in ("hypot","atan2") for s in ("f","","l"))
        if unit == "io":
            allowed.add("__npk_vdso")
        if unit in ("core", "language"):
            allowed.add("environ")
        if unit == "pthreads":
            allowed.update(["environ", "__npk_launch", "__npk_end", "exit", "__npk_fork_snapshot", "__npk_tcache_flush",
                            "__npk_identity_change", "__npk_identity_signal", "__npk_account_hook"])
        if unit == "thread_entry":
            allowed.update(["__npk_start", "__npk_vfork_child"])
        if unit == "finish":
            allowed.update(["__npk_dl_pin", "_Exit", "fflush", "__npk_tls_dtors", "__npk_fini"])
        require(set(refs) <= allowed, f"{unit} unexpected calls {refs}")
    # LLVM can lower a loop back to the very libc routine being defined.
    bad_isa = re.compile(
        r"\t(v[a-z0-9]+|lzcnt|blsi|blsr|blsmsk|bextr|andn|shlx|shrx|sarx|"
        r"bzhi|pext|pdep|mulx|rorx|popcnt|pcmp[ei]str[im]|pshufb|palignr|"
        r"movbe|adcx|adox)\b"
    )
    for unit in ("bytes", "strings", "pic/bytes", "pic/strings"):
        obj = root / (unit + ".o")
        relocs = output("readelf", "-rW", obj)
        for line in relocs.splitlines():
            fields = line.split()
            if line.startswith("Relocation section"):
                legacy = ".text.bzero'" in line or ".text.bcopy'" in line  # these call memset and memmove
            elif len(fields) >= 5 and fields[2].startswith("R_X86_64_") and not legacy:
                require(fields[4] not in PUBLIC, f"recursive libc relocation in {unit}: {line}")
        # Baseline x86-64 fallback functions must never contain AVX/AVX2/BMI2/SSE4 instructions.
        asm = output("objdump", "-d", obj)
        cur = None
        saw_avx2 = False
        for line in asm.splitlines():
            m = re.match(r"^[0-9a-f]+ <([^>]+)>:", line)
            if m:
                cur = m.group(1)
                if "_avx2" in cur:
                    saw_avx2 = True
            elif cur and "_avx2" not in cur:
                require(not bad_isa.search(line), f"non-baseline instruction in {unit} {cur}: {line.strip()}")
        require(saw_avx2, f"{unit} missing runtime-dispatched _avx2 helpers")
    for path in sorted(Path("include").rglob("*.h")):
        subprocess.run(["gcc", *WARNINGS, *LOCAL, "-fsyntax-only", "-xc", "-"],
                       input=f"#include <{path.relative_to('include')}>\n#include <{path.relative_to('include')}>\n", text=True, check=True)
    subprocess.run(["gcc", *WARNINGS, *LOCAL, "-fsyntax-only", "tests/layout.c"], check=True)
    for flags in ([], ["-D_POSIX_C_SOURCE=200809L"], ["-D_POSIX_C_SOURCE=202405L"], ["-D_GNU_SOURCE"]):
        subprocess.run(["gcc", *WARNINGS, *LOCAL, *flags, "-fsyntax-only", "tests/profiles.c"], check=True)
    for cc, feature in product(("gcc", "clang"), ("", "_POSIX_C_SOURCE=200809L", "_POSIX_C_SOURCE=202405L",
                                                 "_XOPEN_SOURCE=500", "_DEFAULT_SOURCE",
                                                 "_LARGEFILE64_SOURCE", "_GNU_SOURCE")):
        flags = ["-D"+feature] if feature else []
        subprocess.run([cc, *WARNINGS, *LOCAL, *flags, "-fsyntax-only",
                        "tests/message_profiles.c", "tests/modules/profiles.c"], check=True)
    for cc, feature in product(("gcc","clang"), ("", "_POSIX_C_SOURCE=199506L", "_POSIX_C_SOURCE=200112L",
                                                "_XOPEN_SOURCE=600", "_DEFAULT_SOURCE", "_GNU_SOURCE")):
        flags = ["-D"+feature] if feature else []
        for source in ("tests/db_profiles.c", "tests/sqlite_profiles.c"):
            subprocess.run([cc, *WARNINGS, *LOCAL, *flags, "-fsyntax-only", source], check=True)


def limit_memory():
    resource.setrlimit(resource.RLIMIT_AS, (24 << 20, 24 << 20))


def run(path, *args, status=0, data=b"", limited=False, cwd=None):
    p = subprocess.run([Path(path).absolute(), *args], cwd=cwd, env={"PROBE": "ok"}, input=data,
                       capture_output=True, timeout=30, preexec_fn=limit_memory if limited else None)
    require(p.returncode == status and not p.stderr,
            f"{path} exited {p.returncode}, expected {status}. stderr {p.stderr!r}")
    return p.stdout


def executable(path):
    ph = output("readelf", "-lW", path)
    require("INTERP" not in ph and "DYNAMIC" not in ph and "RWE" not in ph and "GNU_STACK" in ph,
            f"{path} unexpected program headers")
    require(not output("nm", "-u", path).strip(), f"{path} has unresolved symbols")


def variadic(root, compilers=("gcc", "clang"), lib=None, newer="c2x"):
    lib = lib or root
    for cc, standard in product(compilers, ("c17", newer)):
        path = lib / ("variadic-" + cc + ("-" + standard if standard != "c17" else ""))
        obj = path.with_suffix(".o")
        subprocess.run([cc, "-std=" + standard, "-" + root.name, *LOCAL, "-fno-builtin",
                        "-c", "tests/variadic.c", "-o", obj], check=True)
        linker = "npkld" if cc == "npkcee" else "ld.lld"
        subprocess.run([linker, "-static", "--gc-sections", "-o", path, lib / "crt1.o",
                        obj, root / "va_probe.o", lib / "libc.a"], check=True)
        run(path)


def smoke(root):
    stack = root / "stack"
    subprocess.run(["nasm", "-f", "elf64", "tests/stack.asm", "-o", root / "stack.o"], check=True)
    subprocess.run(["ld.lld", "-static", "-o", stack, root / "crt1.o", root / "stack.o",
                    root / "libc.a"], check=True)
    run(stack, status=41)
    run(stack, "second", status=41)
    for name in ("entry", "guards", "trap", "shout", "map", "types"):
        source = ("examples/" if name == "shout" else "tests/") + name + ".c"
        compile_c(source, root / name, "npklibc", root.name)
        executable(root / name)
    data = b"a\x00\xffb\n"
    require(run(root / "entry", "check", "", data=data, status=37) == data, "pipe echo mismatch")
    require(run(root / "shout", "Nitpick", "C") == b"NITPICK C\n", "wrong demo output")
    run(root / "trap", status=125)
    run(root / "guards")
    run(root / "map")
    run(root / "map", "guard", status=-11)
    run(root / "map", "unmapped", status=-11)


def allocation(root):
    for lib in ("glibc", "musl", "npklibc"):
        path = root / ("heap-" + lib)
        compile_c("tests/heap.c", path, lib, root.name)
        run(path)
        run(path, "limits", limited=True)
        if lib == "npklibc":
            executable(path)
            run(path, "policy")
            run(path, "burst", limited=True)


def inhibit_abort():
    signal.signal(signal.SIGABRT, signal.SIG_IGN)
    signal.pthread_sigmask(signal.SIG_BLOCK, {signal.SIGABRT})


def termination(root):
    for lib in ("glibc", "musl", "npklibc"):
        path = root / ("finish-" + lib)
        compile_c("tests/finish.c", path, lib, root.name)
        for mode, status, expected in (("q", 40, b"AB"), ("i", 41, b""),
                                       ("e", 43, b"BA"), ("m", 44, b"CBA")):
            require(run(path, mode, status=status) == expected, f"{path} {mode} handler order")
        many = "".join("A" if i % 255 else "B" for i in range(699, 0, -1)).encode()
        if lib != "musl":  # musl has room for 32 quick exit handlers
            require(run(path, "l", status=45) == many + b"A", f"{path} many exit handlers")
            require(run(path, "L", status=46) == many[:-1] + b"AB", f"{path} many quick exit handlers")
        run(path, "a", status=-6)
        p = subprocess.run([path, "f"], capture_output=True, timeout=5)
        require(p.returncode == -6 and not p.stdout and
                all(s in p.stderr for s in (b"finish.c", b"main", b"argc == 0")),
                f"wrong assertion outcome {p}")
        if lib == "npklibc":
            require(run(path, "r", status=42) == b"RA", "recursive exit")
            p = subprocess.run([path, "a"], preexec_fn=inhibit_abort, capture_output=True, timeout=5)
            require(p.returncode == -signal.SIGABRT and not p.stdout, "blocked or ignored abort")
    compile_c("tests/finish.c", root / "disabled", "npklibc", root.name, flags=["-DNDEBUG"])
    require(run(root / "disabled", "f", status=5) == b"A", "NDEBUG assertion evaluated")


def services(root):
    for standard in ("c17", "c2x"):
        path = root / ("binary-" + standard)
        compile_c("tests/binary.c", path, "npklibc", root.name, standard=standard)
        run(path)
    compile_c("tests/pressure.c", root / "pressure", "npklibc", root.name)
    run(root / "pressure", limited=True)
    for name, length in (("text", 0), ("util", 0), ("numbers", 29376)):
        compare(root, name, length)


def qoi(root):
    references = []
    for lib in ("glibc", "musl", "npklibc"):
        path = root / ("pixels-" + lib)
        compile_c("examples/pixels.c", path, lib, root.name, flags=["-I.tools/qoi"])
        if lib == "npklibc":
            executable(path)
            # Input fits, the codec's output allocation will exceed RLIMIT_AS.
            require(not run(path, "encode", "2048", "1024", data=bytes(8 << 20),
                            limited=True, status=4), "QOI failure emitted output")
        references.append(pixels.exercise(run, path))
    require(references[0] == references[1] == references[2], "QOI encoders disagree")
    (root / "qoi.trace").write_bytes(references[0])
    fail = root / "pixel_fail"
    compile_c("tests/pixel_fail.c", fail, "npklibc", root.name, flags=["-I.tools/qoi"])
    for step in ("1", "2"):
        require(not run(fail, step, "encode", "1", "1", data=bytes(4), status=4),
                f"QOI encoder allocation failure {step}")
        require(not run(fail, step, "decode", data=references[0][:4096], status=4),
                f"QOI decoder input allocation failure {step}")
    require(not run(fail, "2", "decode", data=pixels.BLACK, status=4),
            "QOI decoder output allocation failure")
    print(f"{root} QOI matched {len(references[0])} encoded bytes and every decoded pixel")


def file_case(path, *args, status=0, data=b"", limited=False):
    with tempfile.TemporaryDirectory(dir=path.parent) as directory:
        result = run(path, *args, cwd=directory, status=status, data=data, limited=limited)
        leftovers = list(Path(directory).iterdir())
        require(not leftovers, f"{path} leftover files {leftovers}")
        return result


def filesystem(root):
    compile_c("tests/buffering.c", root / "buffering", "npklibc", root.name)
    file_case(root / "buffering", limited=True)
    compile_c("tests/memlimits.c", root / "memlimits", "npklibc", root.name)
    file_case(root / "memlimits", limited=True)
    for name in ("descriptors", "streams", "memory"):
        for lib in ("glibc", "musl", "npklibc"):
            path = root / (name + "-" + lib)
            compile_c(f"tests/{name}.c", path, lib, root.name)
            if lib == "npklibc":
                executable(path)
            require(not file_case(path), f"{path} unexpected output")
        print(f"{root} {name} passed across all three libraries")

    for lib in ("glibc", "musl", "npklibc"):
        size = root / ("memsize-" + lib)
        compile_c("research/memsize.c", size, lib, root.name)
        if lib == "npklibc":
            run(size, status=6)
        else:
            result = subprocess.run([size], timeout=5)
            require(result.returncode in (2, 6), f"{lib} unexpected memory stream result")
            print(f"{lib} size after seek and close {result.returncode}")
        path = root / ("standard-" + lib)
        compile_c("tests/standard.c", path, lib, root.name)
        for mode, code, expected in (("normal", 21, b"ABlast\n"), ("quick", 22, b""), ("immediate", 23, b"")):
            p = subprocess.run([path, mode], input=b"\xff", capture_output=True, timeout=5)
            require((p.returncode, p.stdout, p.stderr) == (code, expected, b"!"), f"standard streams {p}")


def utilities(root):
    reference = None
    for lib in ("glibc", "musl", "npklibc"):
        paths = programs.build(root, lib)
        if lib == "npklibc":
            for path in paths:
                executable(path)
        traces = programs.exercise(run, *paths)
        if reference is None:
            reference = traces
        require(traces == reference, f"{lib} XXH64 or gzip bytes differ from glibc")


def applications(root):
    for lib in ("glibc", "musl", "npklibc"):
        copy = root / ("copy-" + lib)
        image = root / ("qoi_file-" + lib)
        compile_c("examples/copy.c", copy, lib, root.name)
        compile_c("tests/qoi_file.c", image, lib, root.name, flags=["-I.tools/qoi"])
        if lib == "npklibc":
            executable(copy)
            executable(image)
        file_programs.exercise(run, copy, image, root / "pixels-glibc")


def check_diagnostics(path):
    p = subprocess.run([path], capture_output=True, timeout=5, env={"LC_ALL": "C"})
    expected = b"input: No such file or directory\nInvalid argument\nNo such file or directory\n"
    require((p.returncode, p.stdout, p.stderr) == (0, b"", expected), f"diagnostics mismatch {p}")


def diagnostics(root):
    for lib in ("glibc", "musl", "npklibc"):
        path = root / ("diagnostics-" + lib)
        compile_c("tests/diagnostics.c", path, lib, root.name)
        check_diagnostics(path)
        if lib != "musl":
            gnu = root / ("diagnostics-gnu-" + lib)
            compile_c("tests/diagnostics.c", gnu, lib, root.name, flags=["-D_GNU_SOURCE"])
            check_diagnostics(gnu)


def formatting(root):
    compare(root, "render", 12430)
    compare(root, "scan", 0)
    limits = root / "render_limits"
    compile_c("tests/render_limits.c", limits, "npklibc", root.name)
    run(limits, limited=True)


def differential(root):
    compare(root, "compare", 12997)


def compare(root, name, length):
    traces = []
    for lib in ("glibc", "musl", "npklibc"):
        path = root / (name + "-" + lib)
        compile_c(f"tests/{name}.c", path, lib, root.name)
        if lib == "npklibc":
            executable(path)
        data = run(path)
        (root / (name + "-" + lib + ".trace")).write_bytes(data)
        require(len(data) == length, f"{path} incomplete transcript")
        if traces and traces[0] != data:
            offset = next(i for i, (a, b) in enumerate(zip(traces[0], data)) if a != b)
            sys.exit(f"{path} differs from glibc at byte {offset}, see {root}/*.trace")
        traces.append(data)
    result = f"matched all {length} bytes" if length else "passed"
    print(f"{root} {name} {result} across glibc, musl and npklibc")


def sqlite(root):
    sqlite_checks.exercise(root, executable)


def resolver(root):
    resolver_checks.exercise(root, executable, run)


def names(root):
    names_checks.exercise(root, executable)


def messages(root):
    message_checks.exercise(root, executable, run)


def network(root):
    network_checks.exercise(root, executable, run)


def primitives(root):
    thread_checks.cancellation(root, executable, run)
    thread_checks.primitives(root, executable, run)


def synchronization(root):
    thread_checks.synchronization(root, executable, run)


def threads(root):
    thread_checks.exercise(root, executable, run)


def modules(root):
    module_checks.exercise(root)


def binding(root):
    binding_checks.exercise(root)


def loader(root):
    loader_checks.exercise(root)


def edges(root):
    loader_edges.exercise(root)


def pie(root):
    pie_checks.exercise(root)


def tls(root):
    tls_checks.exercise(root, executable, run)


def lua(root):
    lua_checks.exercise(root, executable)


def system(root):
    system_programs.services(root)
    system_programs.applications(root, executable)


def shell(root):
    shell_checks.exercise(root, executable)


def headers(root):
    if root.name == "O0":
        header_checks.exercise(root)


def rules(root):
    rule_checks.exercise(root)


def perf_guards(root):
    gcc_std = "c23" if profile_checks.compiler_supports_c23("gcc") else "c17"
    for lib, cc, std, flags in (
        ("npklibc", "clang", "c23", ["-DCHECK_NPK"]),
        ("npklibc", "gcc", gcc_std, ["-DCHECK_NPK"]),
        ("glibc", "gcc", "c17", ["-pthread"]),
        ("musl", "gcc", "c17", ["-pthread"]),
    ):
        path = root / f"perf_guards-{lib}-{cc}"
        compile_c("tests/perf_guards.c", path, lib, root.name, cc=cc, standard=std, flags=flags)
        if lib == "npklibc":
            executable(path)
        require(run(path) == b"perf_guards ok\n", f"{path} unexpected output")
    if root.name == "O2":
        for cc, std in (("clang", "c23"), ("gcc", gcc_std)):
            pie_obj = root / f"perf_guards-{cc}-pie.o"
            subprocess.run([cc, f"-std={std}", *LOCAL, *WARNINGS[1:], "-fno-builtin", "-U_FORTIFY_SOURCE",
                            "-O2", "-fPIE", "-DCHECK_NPK", "-c", "tests/perf_guards.c", "-o", str(pie_obj)], check=True)
            pie_bin = root / f"perf_guards-{cc}-pie"
            subprocess.run(["ld.lld", "-pie", "--no-dynamic-linker", "-z", "text", "-z", "now", "-z", "relro",
                            "--gc-sections", "-o", str(pie_bin), str(root / "rcrt1.o"), str(pie_obj),
                            str(root / "libc-pie.a")], check=True)
            require(run(pie_bin) == b"perf_guards ok\n", f"{pie_bin} unexpected output")
            pic_obj = root / f"perf_guards-{cc}-pic.o"
            subprocess.run([cc, f"-std={std}", *LOCAL, *WARNINGS[1:], "-fno-builtin", "-U_FORTIFY_SOURCE",
                            "-O2", "-fPIC", "-DCHECK_NPK", "-c", "tests/perf_guards.c", "-o", str(pic_obj)], check=True)
            sh_bin = root / f"perf_guards-{cc}-shared"
            subprocess.run(["ld.lld", "-pie", "-z", "text", "-z", "now", "-z", "relro", "--gc-sections",
                            "--dynamic-linker", str((root / "ld-npk.so.1").resolve()),
                            "-rpath", str(root.resolve()), "-o", str(sh_bin),
                            str(root / "dcrt1.o"), str(pic_obj), str(root / "libnpkc.so.1")], check=True)
            require(run(sh_bin) == b"perf_guards ok\n", f"{sh_bin} unexpected output")
    print(f"{root} perf_guards passed (native + fallback CPU + guards + tcache)")


def profiles(root):
    if root.name == "O0":
        profile_checks.exercise(root)
    else:
        profile_checks.conformance(root)


def release(root):
    release_checks.exercise(root, executable)


def packaging(root):
    install_checks.exercise(root)


def feasibility(root):
    abi_feasibility.exercise(root)


if __name__ == "__main__":
    for level in ("O0", "O2"):
        folder = Path("build") / level
        for test in (artifacts, headers, cxx_checks.exercise, own_names.exercise, rules, perf_guards, release, packaging, feasibility, profiles, shell, ipc_checks.exercise, unix_checks.exercise, locale_checks.exercise, modules, binding, loader, edges, pie, differential, sqlite, resolver, names, messages, network, primitives, synchronization, threads, tls, allocation, lua, wide_checks.exercise, floating.exercise, trans_oracle.exercise, advanced.exercise, bessel.exercise, variadic, smoke, services, termination, qoi, filesystem, formatting, diagnostics, applications, utilities, system):
            print(f"{level} {test.__name__}", flush=True)
            test(folder)
