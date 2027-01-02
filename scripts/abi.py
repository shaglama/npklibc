#!/usr/bin/env python3
"""Emit the C side of the pinned Nitpick ABI. Never rewrite compiler output."""
from pathlib import Path
import re
import sys
import locale_abi
import shared_abi
import wide_abi

# Literal IR types keep the public signatures independent of compiler output.
SIGNATURES = {
    "loader": {"__npk_load": "i64 addr i64 i64 i64"},
    "relocate": {"__npk_relocate": "i64 ptr i64 i64 ptr"},
    "words": {
        "wordexp": "i32 addr ptr i32:environ &dot &home_key &ifs_key &__npk_passwd_path encoding heap current errno",
        "wordfree": "void ptr:heap",
    },
    "regex": {
        "regcomp": "i32 ptr addr i32:encoding heap",
        "regexec": "i32 ptr addr i64 ptr i32:heap",
        "regerror": "i64 i32 addr addr i64:&regex_errors",
        "regfree": "void ptr:heap",
    },
    "convert": {
        "iconv_open": "addr addr addr:heap errno",
        "iconv": "i64 addr ptr ptr ptr ptr:codepages errno",
        "iconv_close": "i32 addr:heap errno",
    },
    "accounts": {
        "getpwuid_r": "i32 i32 addr addr i64 ptr:heap current &__npk_passwd_path",
        "getpwuid": "addr i32:heap current &__npk_passwd_path &pwentry",
        "getpwnam_r": "i32 addr addr addr i64 ptr:heap current &__npk_passwd_path",
        "getpwnam": "addr addr:heap current &__npk_passwd_path &pwentry",
        "setpwent": "void:pwdb heap",
        "endpwent": "void:pwdb heap",
        "getpwent_r": "i32 addr addr i64 ptr:heap current &__npk_passwd_path pwdb",
        "getpwent": "addr:heap current &__npk_passwd_path pwdb &pwentry",
        "fgetpwent_r": "i32 ptr addr addr i64 ptr:streams heap errno",
        "fgetpwent": "addr ptr:streams heap errno &pwentry",
        "putpwent": "i32 ptr ptr:heap errno",
        "getgrgid_r": "i32 i32 addr addr i64 ptr:heap current &__npk_group_path",
        "getgrgid": "addr i32:heap current &__npk_group_path &grentry",
        "getgrnam_r": "i32 addr addr addr i64 ptr:heap current &__npk_group_path",
        "getgrnam": "addr addr:heap current &__npk_group_path &grentry",
        "setgrent": "void:grdb heap",
        "endgrent": "void:grdb heap",
        "getgrent_r": "i32 addr addr i64 ptr:heap current &__npk_group_path grdb",
        "getgrent": "addr:heap current &__npk_group_path grdb &grentry",
        "fgetgrent_r": "i32 ptr addr addr i64 ptr:streams heap errno",
        "fgetgrent": "addr ptr:streams heap errno &grentry",
        "putgrent": "i32 ptr ptr:heap errno",
        "getgrouplist": "i32 addr i32 ptr ptr:heap current &__npk_group_path",
        "__npk_initial_groups": "addr addr i32 ptr:heap current &__npk_group_path",
        "__npk_account_release": "void:heap &pwentry &grentry",
    },
    "legacy_db": {
        "gethostbyname": "addr addr:heap current &__npk_dbpaths work &dbhost db_herr",
        "gethostbyname2": "addr addr i32:heap current &__npk_dbpaths work &dbhost db_herr",
        "gethostbyaddr": "addr addr i32 i32:heap current &__npk_dbpaths work &dbhost db_herr",
        "getservbyname": "addr addr addr:heap current &__npk_dbpaths &dbserv",
        "getservbyport": "addr i32 addr:heap current &__npk_dbpaths &dbserv",
        "hstrerror": "addr i32:&host_errors",
        "sethostent": "void i32:hostdb heap",
        "endhostent": "void:hostdb heap",
        "gethostent": "addr:heap current &__npk_dbpaths hostdb &dbhost",
        "setservent": "void i32:servdb heap",
        "endservent": "void:servdb heap",
        "getservent": "addr:heap current &__npk_dbpaths servdb &dbserv",
        "getprotobyname": "addr addr:heap current &__npk_proto_path &dbproto",
        "getprotobynumber": "addr i32:heap current &__npk_proto_path &dbproto",
        "setprotoent": "void i32:protodb heap",
        "endprotoent": "void:protodb heap",
        "getprotoent": "addr:heap current &__npk_proto_path protodb &dbproto",
        "getnetbyname": "addr addr:heap current &__npk_net_path &dbnet",
        "getnetbyaddr": "addr i32 i32:heap current &__npk_net_path &dbnet",
        "setnetent": "void i32:netdb_cur heap",
        "endnetent": "void:netdb_cur heap",
        "getnetent": "addr:heap current &__npk_net_path netdb_cur &dbnet",
    },
    "resolver": {
        "getaddrinfo": "i32 addr addr ptr ptr:heap current &__npk_dbpaths work",
        "freeaddrinfo": "void addr:heap",
        "getnameinfo": "i32 addr i32 addr i32 addr i32 i32:heap current &__npk_dbpaths work",
        "gai_strerror": "addr i32:&gai_errors",
    },
    "inet": {
        "htons": "i16 i16", "htonl": "i32 i32",
        # The SysV ABI passes and returns a single-field struct in_addr as i32.
        "inet_addr": "i32 ptr", "inet_aton": "i32 ptr ptr", "inet_ntoa": "ptr i32:ntoa",
        "inet_network": "i32 ptr", "inet_makeaddr": "i32 i32 i32",
        "inet_netof": "i32 i32", "inet_lnaof": "i32 i32",
        "inet_pton": "i32 i32 ptr ptr:current", "inet_ntop": "ptr i32 ptr ptr i32:current",
    },
    "net": {
        "sendmsg": "i64 i32 ptr i32", "recvmsg": "i64 i32 ptr i32",
        "sendmmsg": "i32 i32 ptr i32 i32", "recvmmsg": "i32 i32 ptr i32 i32 ptr",
        "socket": "i32 i32 i32 i32", "socketpair": "i32 i32 i32 i32 ptr",
        "bind": "i32 i32 ptr i32", "listen": "i32 i32 i32", "shutdown": "i32 i32 i32",
        "getsockname": "i32 i32 ptr ptr", "getpeername": "i32 i32 ptr ptr",
        "getsockopt": "i32 i32 i32 i32 ptr ptr", "setsockopt": "i32 i32 i32 i32 ptr i32",
        "connect": "i32 i32 ptr i32", "accept": "i32 i32 ptr ptr",
        "accept4": "i32 i32 ptr ptr i32", "send": "i64 i32 ptr i64 i32",
        "recv": "i64 i32 ptr i64 i32", "sendto": "i64 i32 ptr i64 i32 ptr i32",
        "recvfrom": "i64 i32 ptr i64 i32 ptr ptr", "epoll_create": "i32 i32",
        "epoll_create1": "i32 i32", "epoll_ctl": "i32 i32 i32 i32 ptr",
        "epoll_wait": "i32 i32 ptr i32 i32", "poll": "i32 ptr i64 i32:current",
        "ppoll": "i32 ptr i64 ptr ptr:current", "select": "i32 i32 ptr ptr ptr ptr:current",
        "pselect": "i32 i32 ptr ptr ptr ptr ptr:current", "epoll_pwait": "i32 i32 ptr i32 i32 ptr",
        "epoll_pwait2": "i32 i32 ptr i32 ptr ptr",
        "sockatmark": "i32 i32",
    },
    "paired": {"__npk_paired": "i32 addr addr i32:&fast &tails",
               "__npk_halves": "i32 addr addr i32:&fast"},
    "ordinary": {"__npk_ordinary": "i32 addr i32:&ordinary",
                 "__npk_fast_plane": "i32 addr i32:&ordinary"},
    "bessel": {"__npk_bessel": "i32 addr i32 i32:&constants &digits &deep fp errno"},
    "advanced": {"__npk_special": "i32 addr addr addr i64 i32:&constants &coeff &deep fp errno",
                 "__npk_plane": "i32 addr addr i64 i32:&constants &digits fp errno"},
    "quick": {"__npk_quick": "i32 addr addr i32:&fast",
              "__npk_single": "i32 addr addr i32:&fast"},
    "trans": {"__npk_trans": "i32 addr addr i64 i32:&constants &digits fp errno"},
    "math": {"__npk_whole": "i64 i64 i64 i32 i32",
             "__npk_element": "i64 addr i64 i32 i64 addr:fp errno"},
    "va_probe": {"probe": "i64 ptr i32 ptr"},
    "bytes": {
        "memcpy": "ptr ptr ptr i64", "memmove": "ptr ptr ptr i64",
        "memset": "ptr ptr i32 i64", "memset_explicit": "ptr ptr i32 i64",
        "memcmp": "i32 ptr ptr i64",
        "memchr": "ptr ptr i32 i64",
        "mempcpy": "ptr ptr ptr i64", "memccpy": "ptr ptr ptr i32 i64",
        "memrchr": "ptr ptr i32 i64", "swab": "void ptr ptr i64",
    },
    "strings": {
        "strlen": "i64 ptr", "strnlen": "i64 ptr i64",
        "strcoll": "i32 ptr ptr", "strxfrm": "i64 ptr ptr i64",
        "strcmp": "i32 ptr ptr", "strncmp": "i32 ptr ptr i64",
        "strchr": "ptr ptr i32", "strrchr": "ptr ptr i32",
        "strchrnul": "ptr ptr i32", "strverscmp": "i32 ptr ptr",
        "strcpy": "ptr ptr ptr", "strncpy": "ptr ptr ptr i64",
        "stpcpy": "ptr ptr ptr", "stpncpy": "ptr ptr ptr i64",
    },
    "ctype": dict.fromkeys(
        "isalnum isalpha isblank iscntrl isdigit isgraph islower isprint "
        "ispunct isspace isupper isxdigit tolower toupper isascii toascii".split(), "i32 i32"),
    "wstrings": {
        "wmemcpy": "ptr ptr ptr i64", "wmempcpy": "ptr ptr ptr i64", "wmemmove": "ptr ptr ptr i64",
        "wmemset": "ptr ptr i32 i64", "wmemchr": "ptr ptr i32 i64", "wmemcmp": "i32 ptr ptr i64",
        "wcsnlen": "i64 ptr i64", "wcslen": "i64 ptr", "wcsdup": "addr ptr:heap errno",
        "wcpcpy": "ptr ptr ptr", "wcscpy": "ptr ptr ptr", "wcpncpy": "ptr ptr ptr i64",
        "wcsncpy": "ptr ptr ptr i64", "wcsncat": "ptr ptr ptr i64", "wcscat": "ptr ptr ptr",
        "wcsncmp": "i32 ptr ptr i64", "wcscmp": "i32 ptr ptr", "wcscoll": "i32 ptr ptr",
        "wcsxfrm": "i64 ptr ptr i64", "wcschrnul": "ptr ptr i32", "wcschr": "ptr ptr i32",
        "wcsrchr": "ptr ptr i32", "wcsspn": "i64 ptr ptr", "wcscspn": "i64 ptr ptr",
        "wcspbrk": "ptr ptr ptr", "wcstok": "addr addr ptr ptr",
        "wcsstr": "ptr ptr ptr", "wcswcs": "ptr ptr ptr",
        "wcslcpy": "i64 ptr ptr i64", "wcslcat": "i64 ptr ptr i64",
    },
    "wide": wide_abi.SIGNATURES,
    "multibyte": {
        "btowc": "i32 i32", "wctob": "i32 i32", "mbsinit": "i32 ptr",
        "mblen": "i32 ptr i64:lc_state errno",
        "mbtowc": "i32 ptr ptr i64:lc_state errno",
        "wctomb": "i32 ptr i32:lc_state errno",
        "mbstowcs": "i64 ptr addr i64:lc_state errno",
        "wcstombs": "i64 ptr addr i64:lc_state errno",
        **{name: sig + f":mb_{name} lc_state errno" for name, sig in {
            "mbrlen": "i64 ptr i64 ptr",
            "mbrtowc": "i64 ptr ptr i64 ptr", "wcrtomb": "i64 ptr i32 ptr",
            "mbrtoc8": "i64 ptr ptr i64 ptr", "c8rtomb": "i64 ptr i8 ptr",
            "mbrtoc16": "i64 ptr ptr i64 ptr", "c16rtomb": "i64 ptr i16 ptr",
            "mbrtoc32": "i64 ptr ptr i64 ptr", "c32rtomb": "i64 ptr i32 ptr",
            "mbsrtowcs": "i64 ptr ptr i64 ptr", "wcsrtombs": "i64 ptr ptr i64 ptr",
            "mbsnrtowcs": "i64 ptr ptr i64 i64 ptr", "wcsnrtombs": "i64 ptr ptr i64 i64 ptr",
        }.items()},
    },
    "locales": {
        "setlocale": "addr i32 addr:lc_state lc_names lc_keys environ lc_slots &lc_reply errno",
        "localeconv": "addr:lc_state lc_conv",
        "__npk_mb_cur_max": "i64:lc_state", "__npk_format_locale": "i64:lc_state",
        "newlocale": "addr i32 addr addr:&lc_slots lc_names lc_keys environ errno",
        "duplocale": "addr addr:lc_state &lc_slots errno",
        "freelocale": "void addr",
        "uselocale": "addr addr:lc_state &lc_slots errno",
        "getlocalename_l": "addr i32 addr:lc_state &lc_slots lc_names lc_keys &lc_reply",
        "__npk_locale_name": "addr i32 addr ptr:lc_state &lc_slots lc_names",
        "nl_langinfo": "addr i32:lc_state lc_slots lc_names lc_text lc_time",
        "nl_langinfo_l": "addr i32 addr:&lc_slots lc_names lc_text lc_time",
    },
    "env": {
        "getenv": "addr addr:environ", "secure_getenv": "addr addr:environ __npk_secure",
        "setenv": "i32 addr addr i32:environ envstate heap errno",
        "putenv": "i32 addr:environ envstate heap errno",
        "unsetenv": "i32 addr:environ envstate heap errno",
        "clearenv": "i32:environ envstate heap",
    },
    "text": {
        "strdup": "addr addr:heap tcache errno", "strndup": "addr addr i64:heap tcache errno",
        "strcat": "ptr ptr ptr", "strncat": "ptr ptr ptr i64",
        "strspn": "i64 ptr ptr", "strcspn": "i64 ptr ptr", "strpbrk": "ptr ptr ptr",
        "strtok": "addr addr ptr:token", "strtok_r": "addr addr ptr ptr",
        "strstr": "ptr ptr ptr",
        "memmem": "ptr ptr i64 ptr i64",
        "strlcpy": "i64 ptr ptr i64", "strlcat": "i64 ptr ptr i64",
        "getsubopt": "i32 ptr ptr ptr",
    },
    "monetary": {
        "__npk_vstrfmon": "i64 ptr i64 ptr ptr:lc_state lc_conv work fp errno",
        "__npk_vstrfmon_l": "i64 ptr i64 addr ptr ptr:&lc_slots lc_conv work fp errno",
    },
    "search": {
        "insque": "void addr addr",
        "remque": "void addr",
        "__npk_lsearch_step": "i32 ptr addr addr ptr i64 i32 i32",
        "hcreate": "i32 i64:htab heap errno",
        "hdestroy": "void:htab heap",
        "hsearch": "addr addr addr i32:htab errno",
        "__npk_tree_step": "i32 ptr addr ptr i32 i32:heap errno",
        "__npk_twalk_step": "i32 ptr addr",
        "__npk_tdestroy_step": "i32 ptr addr i32:heap",
    },
    "syslog": {
        "openlog": "void addr i32 i32:log_state &__npk_log_path",
        "closelog": "void:log_state",
        "setlogmask": "i32 i32:log_state",
        "__npk_log_enabled": "i32 i32:log_state",
        "__npk_vsyslog_at": "addr i32 addr ptr ptr:log_state messages scratch &__npk_log_path encoding heap work fp errno",
        "__npk_log_finish": "void addr:&__npk_log_path &__npk_console_path heap errno",
    },
    "fmtmsg": {
        "fmtmsg": "i32 i64 addr i32 addr addr addr:environ &msgverb_key &__npk_console_path heap errno",
    },
    "intl": {
        "textdomain": "addr addr:intl_state &intl_defaults heap errno",
        "bindtextdomain": "addr addr addr:intl_state &intl_default_dir heap errno",
        "bind_textdomain_codeset": "addr addr addr:intl_state heap errno",
        "__npk_message": "addr addr addr addr i64 i32 addr i64:intl_state &intl_defaults environ &intl_keys codepages heap errno",
        "__npk_catopen_at": "addr addr i32 addr:environ &intl_keys &intl_defaults heap errno",
        "catgets": "addr addr i32 i32 addr:errno",
        "catclose": "i32 addr:heap errno",
        "setutxent": "void",
        "endutxent": "void",
        "getutxent": "addr",
        "getutxid": "addr addr",
        "getutxline": "addr addr",
        "pututxline": "addr addr",
    },
    "util": {
        "abs": "i32 i32", "labs": "i64 i64", "div": "i64 i32 i32",
        "__npk_quotient": "i64 i64 i64 ptr", "srand": "void i32:seed", "rand": "i32:seed",
        "ffs": "i32 i32", "ffsl": "i32 i64",
        "htobe16": "i16 i16", "htobe32": "i32 i32", "htobe64": "i64 i64",
        "htole16": "i16 i16", "htole32": "i32 i32", "htole64": "i64 i64",
    },
    "prng": {
        "__npk_step48": "i64 ptr:rand48", "srand48": "void i64:rand48",
        "seed48": "ptr ptr:rand48", "lcong48": "void ptr:rand48",
        "random": "i64:feedback &feedback_table", "srandom": "void i32:feedback &feedback_table",
        "initstate": "addr i32 addr i64:feedback &feedback_table errno",
        "setstate": "addr addr:feedback &feedback_table errno",
        "rand_r": "i32 ptr", "l64a": "ptr i64:radix64", "a64l": "i64 ptr",
    },
    "stdbit": {
        **{f"__npk_stdc_{op}": "i32 i64 i32" for op in (
            "leading_zeros", "leading_ones", "trailing_zeros", "trailing_ones",
            "first_leading_zero", "first_leading_one", "first_trailing_zero", "first_trailing_one",
            "count_zeros", "count_ones", "has_single_bit", "bit_width")},
        "__npk_stdc_bit_floor": "i64 i64 i32",
        "__npk_stdc_bit_ceil": "i64 i64 i32",
    },
    "order": {
        "__npk_sort_step": "i32 ptr addr i64 i64 i32",
        "__npk_find_step": "i32 ptr addr addr i64 i64 i32",
    },
    "thread_lock": {"__npk_library_lock": "void ptr", "__npk_library_unlock": "void ptr"},
    "thread_cancel": {
        "pthread_testcancel": "void:current", "pthread_setcancelstate": "i32 i32 ptr:current",
        "pthread_setcanceltype": "i32 i32 ptr:current", "__npk_cancel_finish": "void:current",
    },
    "core": {"__npk_fork_snapshot": "i32:streams heap current shells errno"},
    "pthreads": {
        "__npk_worker_mask": "i64", "__npk_worker_restore": "void i64",
        "pthread_atfork": "i32 addr addr addr:hooks registry",
        "__npk_fork_count": "i64:hooks", "__npk_fork_hook": "addr i64 i64 i32:hooks",
        "__npk_fork_enter": "i64:registry keys __npk_shared current tls_image names engine",
        "__npk_fork_leave": "void i32 i64:registry keys __npk_shared current tls_image names engine",
        "pthread_cancel": "i32 i64:&__npk_cancel_signal &npk_restore registry current",
        "pthread_getschedparam": "i32 i64 ptr ptr:registry current",
        "pthread_setschedparam": "i32 i64 i32 ptr:registry current",
        "pthread_setschedprio": "i32 i64 i32:registry current",
        "pthread_setaffinity_np": "i32 i64 i64 ptr:registry current",
        "pthread_getaffinity_np": "i32 i64 i64 ptr:registry current",
        "pthread_kill": "i32 i64 i32:registry current",
        "thrd_join": "i32 i64 ptr:registry current", "thrd_detach": "i32 i64:registry current",
        "pthread_getcpuclockid": "i32 i64 ptr:registry current",
        "_Fork": "i32:registry engine current",
        "__npk_identity": "i32 i32 i64 i64 i64:&__npk_identity_signal &npk_restore __npk_identity_change registry __npk_shared current",
        "pthread_self": "i64:current", "pthread_equal": "i32 i64 i64",
        "pthread_join": "i32 i64 ptr:registry current",
        "pthread_detach": "i32 i64:registry current",
        "pthread_getattr_np": "i32 i64 ptr:registry current",
        "__npk_prepare": "addr ptr:tls_image registry current",
        "__npk_publish": "i32 ptr i64 ptr ptr:registry current",
        "__npk_begin": "i32:registry current",
        "__npk_retire": "i32 addr:registry current",
    },
    "thread_once": {
        "__npk_once_done": "i32 ptr", "__npk_once_enter": "i32 addr addr:current",
        "__npk_once_complete": "void:current", "__npk_cleanup_take": "addr ptr:current",
        "__npk_cleanup_push": "void addr addr addr:current",
    },
    "thread_mutex": {
        "pthread_mutexattr_init": "i32 ptr", "pthread_mutexattr_destroy": "i32 ptr",
        **{f"pthread_mutexattr_get{k}": "i32 ptr ptr" for k in ("type", "robust", "pshared", "protocol")},
        **{f"pthread_mutexattr_set{k}": "i32 ptr i32" for k in ("type", "robust", "pshared", "protocol")},
        "pthread_mutex_init": "i32 ptr ptr", "pthread_mutex_destroy": "i32 ptr",
        "pthread_mutex_lock": "i32 addr:current", "pthread_mutex_trylock": "i32 addr:current",
        "pthread_mutex_timedlock": "i32 addr ptr:current",
        "pthread_mutex_clocklock": "i32 addr i32 ptr:current",
        "pthread_mutex_unlock": "i32 addr:current", "pthread_mutex_consistent": "i32 ptr:current",
    },
    "thread_cond": {
        "pthread_condattr_init": "i32 ptr", "pthread_condattr_destroy": "i32 ptr",
        **{f"pthread_condattr_get{k}": "i32 ptr ptr" for k in ("clock", "pshared")},
        **{f"pthread_condattr_set{k}": "i32 ptr i32" for k in ("clock", "pshared")},
        "pthread_cond_init": "i32 ptr ptr", "pthread_cond_destroy": "i32 ptr",
        "pthread_cond_signal": "i32 ptr", "pthread_cond_broadcast": "i32 ptr",
        "pthread_cond_wait": "i32 ptr addr:waiter current",
        "pthread_cond_timedwait": "i32 ptr addr ptr:waiter current",
        "pthread_cond_clockwait": "i32 ptr addr i32 ptr:waiter current",
    },
    "thread_atomic": {
        "__npk_flag_take": "i32 ptr", "atomic_flag_clear": "void ptr",
        "__atomic_load": "void i64 addr ptr i32:&atomic_locks",
        "__atomic_store": "void i64 addr ptr i32:&atomic_locks",
        "__atomic_exchange": "void i64 addr ptr ptr i32:&atomic_locks",
        "__npk_atomic_compare": "i32 i64 addr ptr ptr:&atomic_locks",
        "__npk_atomic_native": "i32 i64 addr",
    },
    "thread_rw": {
        "pthread_rwlockattr_init": "i32 ptr", "pthread_rwlockattr_destroy": "i32 ptr",
        "pthread_rwlockattr_setpshared": "i32 ptr i32", "pthread_rwlockattr_getpshared": "i32 ptr ptr",
        "pthread_rwlock_init": "i32 ptr ptr", "pthread_rwlock_destroy": "i32 ptr",
        **{f"pthread_rwlock_{prefix}{mode}lock": f"i32 ptr{args}:current"
           for prefix, args in (("", ""), ("try", ""), ("timed", " ptr"), ("clock", " i32 ptr"))
           for mode in ("rd", "wr")},
        "pthread_rwlock_unlock": "i32 ptr",
    },
    "thread_barrier": {
        "pthread_barrier_init": "i32 ptr ptr i32", "pthread_barrier_destroy": "i32 ptr",
        "pthread_barrier_wait": "i32 ptr", "pthread_spin_init": "i32 ptr i32",
        "pthread_spin_destroy": "i32 ptr", "pthread_spin_lock": "i32 ptr",
        "pthread_spin_trylock": "i32 ptr", "pthread_spin_unlock": "i32 ptr",
    },
    "async_io": {
        "__npk_aio_enqueue": "i32 addr i32 addr i32 i32:engine current tls_image",
        "__npk_aio_work": "i32 i64 ptr:engine current",
        "__npk_aio_dispatch": "i32 addr ptr ptr", "__npk_aio_invoke": "addr addr ptr",
        "aio_error": "i32 ptr", "aio_return": "i64 ptr:current",
        "aio_suspend": "i32 ptr i32 ptr:work engine current",
        "__npk_aio_cancel": "i32 i32 addr ptr:engine current",
        "__npk_aio_list": "addr i32 addr i32 ptr:current tls_image",
        "__npk_aio_next": "addr ptr i32 ptr:current",
        "__npk_aio_end": "i32 addr ptr:engine current",
    },
    "timers": {
        "__npk_timer_begin": "i32 i32 ptr ptr ptr:current tls_image",
        "__npk_timer_finish": "i32 i32 addr ptr i32:current",
        "__npk_timer_wait": "addr addr ptr:current",
        "timer_delete": "i32 addr:current", "timer_settime": "i32 addr i32 ptr ptr:current",
        "timer_gettime": "i32 addr ptr:current", "timer_getoverrun": "i32 addr:current",
    },
    "ipc": {
        "__npk_mq_open": "i32 ptr i32 i32 addr:current", "mq_unlink": "i32 ptr:current",
        "__npk_mq_register": "i32 i32 ptr ptr ptr:current tls_image",
        "__npk_mq_listen": "addr ptr ptr:work current", "__npk_mq_ready": "i32 ptr i32:current",
        "shm_open": "i32 ptr i32 i32:work current", "shm_unlink": "i32 ptr:work current",
        "__npk_sem_open": "addr ptr i32 i32 i32:work names current",
        "sem_unlink": "i32 ptr:work current", "sem_close": "i32 addr:names current",
    },
    "thread_sem": {
        "sem_init": "i32 ptr i32 i32:current", "sem_destroy": "i32 ptr",
        "sem_getvalue": "i32 ptr ptr", "sem_post": "i32 addr:current",
        "sem_wait": "i32 addr:current", "sem_trywait": "i32 addr:current",
        "sem_timedwait": "i32 addr ptr:current", "sem_clockwait": "i32 addr i32 ptr:current",
    },
    "thread_c": {
        "__npk_create_result": "i32 i32 i32 i64",
        "thrd_sleep": "i32 ptr ptr:current", "thrd_yield": "void", "sched_yield": "i32:current",
        "tss_create": "i32 ptr addr:keys", "tss_set": "i32 i32 addr:keys current",
        "tss_delete": "void i32:keys", "mtx_init": "i32 ptr i32", "mtx_destroy": "void ptr",
        "mtx_lock": "i32 addr:current", "mtx_trylock": "i32 addr:current",
        "mtx_timedlock": "i32 addr ptr:current", "mtx_unlock": "i32 addr:current",
        "cnd_init": "i32 ptr", "cnd_destroy": "void ptr", "cnd_wait": "i32 ptr addr:waiter current",
        "cnd_timedwait": "i32 ptr addr ptr:waiter current",
        "cnd_signal": "i32 ptr", "cnd_broadcast": "i32 ptr",
    },
    "thread_attr": {
        "pthread_attr_init": "i32 ptr", "pthread_attr_destroy": "i32 ptr",
        "pthread_attr_setstack": "i32 ptr addr i64", "pthread_attr_getstack": "i32 ptr ptr ptr",
        **{f"pthread_attr_get{name}": "i32 ptr ptr" for name in
           ("detachstate", "stacksize", "guardsize", "inheritsched", "scope", "schedpolicy", "schedparam")},
        **{f"pthread_attr_set{name}": "i32 ptr i32" for name in
           ("detachstate", "inheritsched", "scope", "schedpolicy")},
        "pthread_attr_setstacksize": "i32 ptr i64", "pthread_attr_setguardsize": "i32 ptr i64",
        "pthread_attr_setschedparam": "i32 ptr ptr",
    },
    "thread_keys": {
        "pthread_key_create": "i32 ptr addr:keys", "pthread_key_delete": "i32 i32:keys",
        "pthread_getspecific": "addr i32:keys current",
        "pthread_setspecific": "i32 i32 addr:keys current",
        "__npk_key_pop": "addr ptr:keys current",
    },
    "modules": {"__npk_dl_pin": "i32 addr:current tls_image",
                "__npk_dl_lookup": "addr addr addr addr:current tls_image",
                "__npk_dl_step": "addr i64 i64 i64 addr ptr:current tls_image",
                "__npk_dlerror": "addr:current",
                "dladdr": "i32 addr ptr:current tls_image",
                "dlinfo": "i32 addr i32 addr:&link_maps current tls_image"},
    "lifecycle": {"__npk_lifecycle": "addr i64 ptr:tls_image current"},
    "tls": {
        "__tls_get_addr": "addr ptr:current tls_image",
        "__npk_tls_init": "addr ptr i64 i64:current tls_image",
        "__npk_tls_create": "addr addr:tls_image __npk_shared",
        "__npk_tls_release": "i32 addr:current",
        "__cxa_thread_atexit_impl": "i32 addr addr addr:current",
        "__npk_tls_pop": "addr ptr:current",
    },
    "finish": {
        "atexit": "i32 addr:normal", "at_quick_exit": "i32 addr:quick", "__cxa_atexit": "i32 addr addr addr:normal", "__npk_exit_begin": "void:exit_owner",
        "__npk_pop": "addr ptr ptr", "abort": "void", "__npk_assert_fail": "void ptr ptr i32 ptr",
    },
    "real_input": {"__npk_parse_real": "i32 addr addr addr i64:work fp errno"},
    "wnumbers": {
        "wcstol": "i64 addr addr i32:lc_state errno", "wcstoul": "i64 addr addr i32:lc_state errno",
        "__npk_binary_wcstol": "i64 addr addr i32:lc_state errno",
        "__npk_binary_wcstoul": "i64 addr addr i32:lc_state errno",
        "wcstol_l": "i64 addr addr i32 addr:&lc_slots errno",
        "wcstoul_l": "i64 addr addr i32 addr:&lc_slots errno",
        "__npk_parse_wide": "i32 addr addr addr i64 addr:lc_state &lc_slots work fp errno",
    },
    "numbers": {
        "strtol": "i64 addr addr i32:errno", "strtoul": "i64 addr addr i32:errno",
        "__npk_binary_long": "i64 addr addr i32:errno", "__npk_binary_ulong": "i64 addr addr i32:errno",
        "atol": "i64 addr:errno", "atoi": "i32 addr:errno",
    },
    "heap": {
        "malloc": "addr i64:heap tcache errno", "free": "void addr:heap tcache",
        "free_sized": "void addr i64:heap tcache", "free_aligned_sized": "void addr i64 i64:heap tcache",
        "memalignment": "i64 addr",
        "calloc": "addr i64 i64:heap tcache errno", "realloc": "addr addr i64:heap tcache errno",
        "reallocarray": "addr addr i64 i64:heap tcache errno",
        "aligned_alloc": "addr i64 i64:heap tcache errno",
        "posix_memalign": "i32 ptr i64 i64:heap tcache",
        "__npk_tcache_flush": "void:heap tcache",
    },
    "diagnostics": {
        "strerror": "ptr i32:messages scratch", "strerror_r": "ptr i32 ptr i64:messages",
        "__xpg_strerror_r": "i32 i32 ptr i64:messages", "perror": "void ptr:stderr messages heap errno",
        "strsignal": "ptr i32:signames sigbuf",
        "psignal": "void i32 ptr:stderr signames heap errno",
    },
    "scan": {
        **{prefix + "scanf": "i32 addr addr ptr:encoding streams heap work fp errno"
           for prefix in ("vs", "vf", "vsw", "vfw",
                          "__npk_c23_vs", "__npk_c23_vf", "__npk_c23_vsw", "__npk_c23_vfw")},
        **{name: "i32 addr ptr:stdin encoding streams heap work fp errno"
           for name in ("vscanf", "vwscanf", "__npk_c23_vscanf", "__npk_c23_vwscanf")},
    },
    "render": {
        **{name: "i32 addr i64 addr ptr:encoding heap work fp errno" for name in ("vsnprintf", "vswprintf")},
        **{name: "i32 addr addr ptr:encoding heap work fp errno"
           for name in ("vsprintf", "vasprintf", "vfprintf", "vfwprintf")},
        **{name: "i32 addr ptr:stdout encoding heap work fp errno" for name in ("vprintf", "vwprintf")},
        "vdprintf": "i32 i32 addr ptr:encoding heap work fp errno",
        "__npk_strfrom": "i32 addr i64 addr addr i64:heap work fp errno",
    },
    "extended": {
        "tmpfile": "addr:streams heap errno",
        "fmemopen": "addr addr i64 ptr:streams heap errno",
        "open_memstream": "addr addr addr:streams heap errno",
        "getline": "i64 ptr ptr ptr:streams heap errno", "getdelim": "i64 ptr ptr i32 ptr:streams heap errno",
    },
    "wio": {
        "fwide": "i32 ptr i32:encoding",
        "fgetwc": "i32 ptr:encoding streams errno", "getwchar": "i32:stdin encoding streams errno",
        "ungetwc": "i32 i32 ptr:encoding errno", "fgetws": "ptr ptr i32 ptr:encoding streams errno",
        "fputwc": "i32 i32 ptr:encoding heap errno", "putwchar": "i32 i32:stdout encoding heap errno",
        "fputws": "i32 ptr ptr:encoding heap errno",
        "open_wmemstream": "addr addr addr:streams heap errno",
    },
    "stdio": {
        "flockfile": "void ptr:current __npk_shared", "ftrylockfile": "i32 ptr:current __npk_shared", "funlockfile": "void ptr:current __npk_shared",
        "__npk_popen_begin": "addr addr ptr:streams environ &shell heap shells __npk_shared errno",
        "__npk_popen_end": "addr addr i64:streams heap __npk_shared errno",
        "pclose": "i32 addr:streams heap errno current __npk_shared",
        "fopen": "addr addr ptr:streams heap errno", "fdopen": "addr i32 ptr:streams heap errno",
        "freopen": "addr addr ptr addr:streams heap errno current __npk_shared", "fileno": "i32 ptr:errno",
        "fclose": "i32 addr:streams heap errno current __npk_shared", "fflush": "i32 addr:streams errno current __npk_shared",
        "setvbuf": "i32 addr addr i32 i64:heap errno", "setbuf": "void addr addr:heap errno",
        "fread": "i64 ptr i64 i64 ptr:streams errno", "fwrite": "i64 ptr i64 i64 ptr:heap errno",
        "fgetc": "i32 ptr:streams errno", "getchar": "i32:stdin streams errno", "ungetc": "i32 i32 ptr:errno",
        "fgets": "ptr ptr i32 ptr:streams errno", "fputc": "i32 i32 ptr:heap errno",
        "putchar": "i32 i32:stdout heap errno", "fputs": "i32 ptr ptr:heap errno",
        "puts": "i32 ptr:stdout heap errno", "feof": "i32 ptr", "ferror": "i32 ptr",
        "clearerr": "void ptr", "ftell": "i64 ptr:errno", "fseek": "i32 ptr i64 i32:errno",
        "fgetpos": "i32 ptr ptr:errno", "fsetpos": "i32 ptr ptr:errno", "rewind": "void ptr:errno",
    },
    "files": {
        "remove": "i32 ptr:errno", "mkstemp": "i32 ptr:errno",
        "mkostemp": "i32 ptr i32:errno", "mkdtemp": "ptr ptr:errno",
        "tmpnam": "ptr ptr:tmpnam_buf tmpnam_seq errno",
    },
    "directory": {
        "opendir": "addr ptr:heap errno",
        "fdopendir": "addr i32:heap errno",
        "closedir": "i32 addr:heap errno",
        "readdir": "addr addr:errno", "readdir_r": "i32 addr addr ptr:errno",
        "rewinddir": "void ptr:errno",
        "telldir": "i64 ptr",
        "seekdir": "void ptr i64:errno",
        "dirfd": "i32 ptr",
        "getcwd": "addr addr i64:heap errno",
        "realpath": "addr ptr addr:heap errno",
        "basename": "ptr ptr:dot",
        "dirname": "ptr ptr:dot",
        "alphasort": "i32 ptr ptr",
        "versionsort": "i32 ptr ptr",
        "__npk_scandir_step": "i32 ptr ptr i32 i32 i32 ptr:heap errno",
    },
    "walk": {
        "__npk_nftw_step": "i32 ptr ptr i32 i32 i32 ptr ptr i32:heap errno",
    },
    "match": {
        "getopt": "i32 i32 ptr ptr:optarg optind opterr optopt optreset optpos",
        "__npk_getopt_long": "i32 i32 ptr ptr ptr ptr i32:optarg optind opterr optopt optreset optpos optskip environ &posix_key",
        "fnmatch": "i32 ptr ptr i32",
        "strcasecmp": "i32 ptr ptr",
        "strncasecmp": "i32 ptr ptr i64",
    },
    "expand": {
        "__npk_glob_step": "i32 ptr ptr i32 ptr i64:&dot environ &home_key &__npk_passwd_path heap current errno",
        "globfree": "void ptr:heap",
    },
    "clocks": {
        "clock_nanosleep": "i32 i32 i32 ptr ptr:errno",
        "sleep": "i32 i32",
        "timespec_get": "i32 ptr i32",
        "timespec_getres": "i32 ptr i32",
        "clock": "i64",
        "clock_getcpuclockid": "i32 i32 ptr:errno",
    },
    "getdate": {
        "getdate": "ptr ptr:getdate_tm getdate_err &datemsk_key &dates &zone &tzkey environ &universal tzname timezone daylight errno",
    },
    "calendar": {
        "gmtime": "ptr ptr:tm &utc errno",
        "gmtime_r": "ptr ptr ptr:&utc errno",
        "timegm": "i64 ptr:&utc errno",
        "tzset": "void:&zone &tzkey environ &universal tzname timezone daylight",
        "localtime": "ptr ptr:tm &zone &tzkey environ &universal tzname timezone daylight errno",
        "localtime_r": "ptr ptr ptr:&zone &tzkey environ &universal tzname timezone daylight errno",
        "mktime": "i64 ptr:&zone &tzkey environ &universal tzname timezone daylight errno",
    },
    "dates": {
        "asctime_r": "ptr ptr ptr:&dates errno",
        "asctime": "ptr ptr:datebuf &dates errno",
        "ctime_r": "ptr ptr ptr:&dates &zone &tzkey environ &universal tzname timezone daylight errno",
        "ctime": "ptr ptr:datebuf &dates &zone &tzkey environ &universal tzname timezone daylight errno",
        "__npk_log_time": "void ptr:&dates &zone &tzkey environ &universal tzname timezone daylight errno",
        "wcsftime": "i64 ptr i64 addr ptr:&dates &zone &tzkey environ &universal tzname timezone daylight __npk_shared errno",
        "strftime": "i64 ptr i64 addr ptr:&dates &zone &tzkey environ &universal tzname timezone daylight __npk_shared errno",
        "strptime": "ptr ptr addr ptr:&dates &zone &tzkey environ &universal tzname timezone daylight __npk_shared errno",
    },
    "signals": {
        "kill": "i32 i32 i32:errno",
        "sigemptyset": "i32 ptr",
        "sigfillset": "i32 ptr", "pthread_sigmask": "i32 i32 ptr ptr:errno",
        "sigaddset": "i32 ptr i32:errno",
        "sigdelset": "i32 ptr i32:errno",
        "sigismember": "i32 ptr i32:errno",
        "raise": "i32 i32:errno",
        "sigaction": "i32 i32 ptr ptr:npk_handlers &npk_deliver &npk_restore __npk_shared errno",
        "signal": "addr i32 addr:npk_handlers &npk_deliver &npk_restore __npk_shared errno",
        "killpg": "i32 i32 i32:errno",
        "siginterrupt": "i32 i32 i32:npk_handlers &npk_deliver &npk_restore __npk_shared errno",
        "sigtimedwait": "i32 ptr ptr ptr:errno",
        "sigwaitinfo": "i32 ptr ptr:errno",
        "sigwait": "i32 ptr ptr:errno",
        "sigqueue": "i32 i32 i32 i64:errno",
        "sig2str": "i32 i32 ptr:&signal_names", "str2sig": "i32 ptr ptr:&signal_names",
    },
    "execute": {
        "execv": "i32 addr addr:environ errno",
        "execvp": "i32 addr addr:environ &shell errno",
        "execvpe": "i32 addr addr addr:environ &shell errno",
        "vexecl": "i32 addr addr ptr:environ work errno",
        "vexeclp": "i32 addr addr ptr:environ &shell work errno",
        "vexecle": "i32 addr addr ptr:environ work errno",
        "__npk_system_begin": "addr addr ptr:&shell environ shells __npk_shared errno",
        "__npk_system_end": "i32 addr i64:shells __npk_shared errno",
    },
    "spawn": {
        "__npk_spawn_begin": "addr addr addr addr addr addr i32 ptr:environ &shell shells __npk_shared errno",
        "__npk_spawn_end": "i32 addr i64 ptr:__npk_shared errno",
        "__npk_vfork_child": "i32 addr:shells npk_handlers errno",
        "posix_spawn_file_actions_init": "i32 ptr",
        "posix_spawn_file_actions_destroy": "i32 ptr:heap",
        "posix_spawn_file_actions_addclose": "i32 ptr i32:heap",
        "posix_spawn_file_actions_adddup2": "i32 ptr i32 i32:heap",
        "posix_spawn_file_actions_addopen": "i32 ptr i32 ptr i32 i32:heap",
        "posix_spawn_file_actions_addchdir": "i32 ptr ptr:heap",
        "posix_spawn_file_actions_addfchdir": "i32 ptr i32:heap",
        "posix_spawnattr_init": "i32 ptr",
        "posix_spawnattr_destroy": "i32 ptr",
        "posix_spawnattr_getflags": "i32 ptr ptr",
        "posix_spawnattr_setflags": "i32 ptr i16",
        "posix_spawnattr_getpgroup": "i32 ptr ptr",
        "posix_spawnattr_setpgroup": "i32 ptr i32",
        "posix_spawnattr_getsigmask": "i32 ptr ptr",
        "posix_spawnattr_setsigmask": "i32 ptr ptr",
        "posix_spawnattr_getsigdefault": "i32 ptr ptr",
        "posix_spawnattr_setsigdefault": "i32 ptr ptr",
        "posix_spawnattr_getschedpolicy": "i32 ptr ptr",
        "posix_spawnattr_setschedpolicy": "i32 ptr i32",
        "posix_spawnattr_getschedparam": "i32 ptr ptr",
        "posix_spawnattr_setschedparam": "i32 ptr ptr",
    },
    "resources": {
        "isatty": "i32 i32:errno",
        "tcsetattr": "i32 i32 i32 ptr:errno",
        "cfmakeraw": "void addr",
        "cfgetospeed": "i32 ptr",
        "cfgetispeed": "i32 ptr",
        "cfsetispeed": "i32 ptr i32:errno",
        "cfsetospeed": "i32 ptr i32:errno",
        "sysconf": "i64 i32:&sysconf_values __npk_signal_frame errno",
    },
    "posix": {
        "nice": "i32 i32:errno",
        "tcgetpgrp": "i32 i32:errno",
        "tcsetpgrp": "i32 i32 i32:errno",
        "tcgetsid": "i32 i32:errno",
        "gethostname": "i32 ptr i64:errno",
        "ttyname_r": "i32 i32 ptr i64:errno",
        "ttyname": "ptr i32:ttybuf errno",
        "ctermid": "ptr ptr:devtty",
        "getlogin_r": "i32 ptr i64:environ heap current &__npk_passwd_path &logname_key",
        "getlogin": "ptr:loginbuf environ heap current &__npk_passwd_path &logname_key",
        "posix_openpt": "i32 i32:errno",
        "grantpt": "i32 i32:errno",
        "unlockpt": "i32 i32:errno",
        "ptsname_r": "i32 i32 ptr i64:errno",
        "ptsname": "ptr i32:ptsbuf errno",
        "statvfs": "i32 ptr ptr:errno",
        "fstatvfs": "i32 i32 ptr:errno",
        "pathconf": "i64 ptr i32:errno",
        "fpathconf": "i64 i32 i32:errno",
        "confstr": "i64 i32 ptr i64:errno",
        "lockf": "i32 i32 i32 i64:errno",
        "posix_fadvise": "i32 i32 i64 i64 i32:errno",
        "posix_fallocate": "i32 i32 i64 i64:errno",
        "posix_madvise": "i32 addr i64 i32:errno",
        "sync": "void",
        "ftok": "i32 ptr i32:errno",
        "if_nametoindex": "i32 ptr:errno",
        "if_indextoname": "ptr i32 ptr:errno",
        "if_nameindex": "addr:heap errno",
        "if_freenameindex": "void addr:heap",
        "posix_close": "i32 i32 i32:errno",
        "getentropy": "i32 ptr i64:errno",
        "gethostid": "i64:work",
        "posix_getdents": "i64 i32 ptr i64 i32:errno",
        "posix_devctl": "i32 i32 i32 addr i64 ptr:errno",
    },
    "vdso": {"__npk_resolve_clock": "addr addr ptr"},
    "io": {
        "sched_setparam": "i32 i32 ptr",
        "sched_getparam": "i32 i32 ptr",
        "sched_setscheduler": "i32 i32 i32 ptr",
        "sched_getscheduler": "i32 i32",
        "sched_get_priority_max": "i32 i32",
        "sched_get_priority_min": "i32 i32",
        "sched_rr_get_interval": "i32 i32 ptr",
        "sched_setaffinity": "i32 i32 i64 ptr",
        "sched_getaffinity": "i32 i32 i64 ptr",
        "mq_close": "i32 i32",
        "mq_getattr": "i32 i32 ptr",
        "mq_setattr": "i32 i32 ptr ptr",
        "mq_send": "i32 i32 ptr i64 i32",
        "mq_timedsend": "i32 i32 ptr i64 i32 ptr",
        "mq_receive": "i64 i32 ptr i64 ptr",
        "mq_timedreceive": "i64 i32 ptr i64 ptr ptr",
        "times": "i64 ptr",
        "uname": "i32 ptr",
        "wait4": "i32 i32 ptr i32 ptr",
        "wait3": "i32 ptr i32 ptr",
        "waitid": "i32 i32 i32 ptr i32",
        "flock": "i32 i32 i32",
        "msync": "i32 addr i64 i32",
        "mlock": "i32 addr i64",
        "munlock": "i32 addr i64",
        "mlockall": "i32 i32",
        "munlockall": "i32",
        "madvise": "i32 addr i64 i32",
        "getpriority": "i32 i32 i32",
        "setpriority": "i32 i32 i32 i32",
        "pread": "i64 i32 ptr i64 i64", "pwrite": "i64 i32 ptr i64 i64",
        "readv": "i64 i32 ptr i32", "writev": "i64 i32 ptr i32",
        "preadv": "i64 i32 ptr i32 i64", "pwritev": "i64 i32 ptr i32 i64",
        "preadv2": "i64 i32 ptr i32 i64 i32", "pwritev2": "i64 i32 ptr i32 i64 i32",
        "getuid": "i32",
        "geteuid": "i32",
        "getgid": "i32",
        "getegid": "i32",
        "getgroups": "i32 i32 ptr",
        "getresuid": "i32 ptr ptr ptr", "getresgid": "i32 ptr ptr ptr",
        "clock_settime": "i32 i32 ptr",
        "fexecve": "i32 i32 ptr ptr",
        "tcgetwinsize": "i32 i32 ptr", "tcsetwinsize": "i32 i32 ptr",
        "getpgrp": "i32",
        "getpgid": "i32 i32",
        "setpgid": "i32 i32 i32", "setpgrp": "i32",
        "getsid": "i32 i32",
        "setsid": "i32",
        "getrlimit": "i32 i32 ptr",
        "setrlimit": "i32 i32 ptr",
        "getrusage": "i32 i32 ptr",
        "tcgetattr": "i32 i32 ptr",
        "tcdrain": "i32 i32",
        "tcflow": "i32 i32 i32",
        "tcflush": "i32 i32 i32",
        "tcsendbreak": "i32 i32 i32",
        "sigprocmask": "i32 i32 ptr ptr",
        "sigpending": "i32 ptr",
        "sigsuspend": "i32 ptr",
        "sigaltstack": "i32 ptr ptr",
        "pause": "i32",
        "getpid": "i32",
        "getppid": "i32",
        "execve": "i32 ptr ptr ptr",
        "waitpid": "i32 i32 ptr i32",
        "wait": "i32 ptr",
        "__npk_clock_syscall": "i32 i32 ptr",
        "clock_getres": "i32 i32 ptr",
        "nanosleep": "i32 ptr ptr",
        "__npk_gettimeofday": "i32 ptr ptr",
        "getitimer": "i32 i32 ptr",
        "setitimer": "i32 i32 ptr ptr",
        "alarm": "i32 i32", "usleep": "i32 i32", "ualarm": "i32 i32 i32",
        "fchmodat": "i32 i32 ptr i32 i32",
        "chdir": "i32 ptr",
        "fchdir": "i32 i32",
        "mkdirat": "i32 i32 ptr i32",
        "link": "i32 ptr ptr",
        "linkat": "i32 i32 ptr i32 ptr i32",
        "symlinkat": "i32 ptr i32 ptr",
        "readlink": "i64 ptr ptr i64",
        "readlinkat": "i64 i32 ptr ptr i64",
        "chmod": "i32 ptr i32",
        "fchmod": "i32 i32 i32",
        "chown": "i32 ptr i32 i32",
        "fchown": "i32 i32 i32 i32",
        "lchown": "i32 ptr i32 i32",
        "fchownat": "i32 i32 ptr i32 i32 i32",
        "utimensat": "i32 i32 ptr ptr i32",
        "futimens": "i32 i32 ptr",
        "faccessat": "i32 i32 ptr i32 i32",
        "mkfifo": "i32 ptr i32",
        "mkfifoat": "i32 i32 ptr i32",
        "fsync": "i32 i32",
        "fdatasync": "i32 i32",
        "__npk_openat": "i32 i32 ptr i32 i32",
        "creat": "i32 ptr i32",
        "__npk_fcntl": "i32 i32 i32 i64",
        "lseek": "i64 i32 i64 i32",
        "dup": "i32 i32",
        "dup2": "i32 i32 i32",
        "dup3": "i32 i32 i32 i32",
        "pipe": "i32 ptr",
        "pipe2": "i32 ptr i32",
        "access": "i32 ptr i32",
        "stat": "i32 ptr ptr",
        "lstat": "i32 ptr ptr",
        "fstat": "i32 i32 ptr",
        "fstatat": "i32 i32 ptr ptr i32",
        "umask": "i32 i32",
        "mkdir": "i32 ptr i32",
        "rmdir": "i32 ptr",
        "symlink": "i32 ptr ptr",
        "truncate": "i32 ptr i64",
        "ftruncate": "i32 i32 i64",
        "unlink": "i32 ptr",
        "unlinkat": "i32 i32 ptr i32",
        "rename": "i32 ptr ptr",
        "renameat": "i32 i32 ptr i32 ptr",
        "read": "i64 i32 ptr i64", "write": "i64 i32 ptr i64", "close": "i32 i32",
        "mmap": "addr addr i64 i32 i32 i32 i64", "mprotect": "i32 addr i64 i32",
        "munmap": "i32 addr i64",
        "__npk_mremap": "addr addr i64 i64 i32 addr",
        "__npk_ioctl": "i32 i32 i64 i64",
        "utime": "i32 ptr ptr", "utimes": "i32 ptr ptr",
        "mknod": "i32 ptr i32 i64", "mknodat": "i32 i32 ptr i32 i64",
        "prlimit": "i32 i32 i32 ptr ptr",
        "msgget": "i32 i32 i32", "msgsnd": "i32 i32 ptr i64 i32",
        "msgrcv": "i64 i32 ptr i64 i64 i32", "msgctl": "i32 i32 i32 ptr",
        "semget": "i32 i32 i32 i32", "semop": "i32 i32 ptr i64",
        "semtimedop": "i32 i32 ptr i64 ptr", "__npk_semctl": "i32 i32 i32 i32 i64",
        "shmget": "i32 i32 i64 i32", "shmat": "addr i32 addr i32",
        "shmdt": "i32 addr", "shmctl": "i32 i32 i32 ptr",
    },
}


def params(types):
    return ", ".join(f"{t} %a{i}" for i, t in enumerate(types))


def wrapper(unit, module, name, sig, ir, explicit_locale=False, predicate=None, unlocked=False):
    # 'addr' crosses as a C pointer and an LP64 integer in Nitpick.
    # Arguments after a colon are private context, absent from the C prototype.
    api, _, context = sig.partition(":")
    ret, *args = api.split()
    ctype = {"addr": "ptr"}
    native = {"addr": "i64", "void": "i32"}
    c_ret, n_ret = ctype.get(ret, ret), native.get(ret, ret)
    c_args = [ctype.get(t, t) for t in args]
    n_args = [native.get(t, t) for t in args]
    result = f"{{ {n_ret}, i32 }}"
    symbol = f"npk.{module}.c_{name.removeprefix('__npk_').removeprefix('__')}"
    if module == "heap" and "tcache" in context.split() and name != "__npk_tcache_flush":
        symbol += "_tc"
    if name in ("memmove", "wmemmove"):
        n_args.append("i8")
    n_args.extend("i64" if arg in ("work", "encoding", "waiter") or arg.startswith("&") else "ptr" for arg in context.split())
    expected = f'define {result} @"{symbol}"({params(n_args)}) "split-stack" null_pointer_is_valid {{'
    if expected not in ir:
        sys.exit(f"Nitpick ABI mismatch, expected {expected}")
    if (module == "bytes" and name != "swab") or (module == "strings" and name != "strverscmp") or \
            name in ("wcslen", "wcsnlen", "wmemchr"):
        # bytes_simd.ll and strings_simd.ll define these entry points.
        return
    if unlocked:
        name = shared_abi.UNLOCKED[name]
    elif predicate:
        # Specialize the descriptor argument of iswctype or iswctype_l.
        c_args.pop(1)
        name = predicate + ("_l" if name.endswith("_l") else "")
    elif explicit_locale:
        c_args.append("ptr")
        name += "_l"
    else:
        print(f'declare {result} @{symbol}({", ".join(n_args)})')
    internal = {"__npk_worker_mask", "__npk_worker_restore",
                "__npk_dl_lookup", "__npk_dl_step", "__npk_dlerror", "__npk_fork_count", "__npk_fork_hook", "__npk_fork_enter", "__npk_fork_leave",
                "__npk_flag_take", "__npk_create_result", "__npk_atomic_compare", "__npk_atomic_native",
                "__npk_once_done", "__npk_once_enter", "__npk_once_complete", "__npk_cleanup_take", "__npk_cancel_finish",
                "__npk_prepare", "__npk_publish", "__npk_begin", "__npk_retire", "__npk_key_pop",
                "__npk_tls_pop", "__npk_parse_wide", "__npk_fast_plane", "__npk_ordinary", "__npk_paired", "__npk_halves", "__npk_special", "__npk_bessel", "__npk_plane", "__npk_quick", "__npk_single", "__npk_trans", "__npk_whole", "__npk_element", "__npk_parse_real", "__npk_pop", "__npk_exit_begin", "__npk_quotient", "__npk_sort_step",
                "__npk_find_step", "__npk_glob_step", "__npk_scandir_step", "__npk_nftw_step",
                "__npk_lsearch_step", "__npk_tree_step", "__npk_twalk_step", "__npk_tdestroy_step",
                "__npk_vstrfmon", "__npk_vstrfmon_l",
                "__npk_spawn_begin", "__npk_spawn_end", "__npk_popen_begin", "__npk_popen_end", "__npk_system_begin", "__npk_system_end",
                "__npk_message", "__npk_catopen_at", "__npk_log_enabled", "__npk_vsyslog_at", "__npk_log_finish", "__npk_account_release",
                "__npk_getopt_long", "__npk_step48", "__npk_identity", "__npk_initial_groups", "__npk_resolve_clock", "__npk_clock_syscall", "__npk_gettimeofday", "__npk_strfrom"}
    private_ipc = module in {"async_io", "ipc", "timers"} and name.startswith("__npk_")
    scope = "internal " if name.startswith("vexec") or name in internal or private_ipc or module == "stdbit" else ""
    if name in ("__npk_dl_pin", "__npk_tcache_flush", "__npk_vfork_child", "__npk_locale_name", "__npk_log_time"):
        scope = "hidden "
    # Specialize shared rounding and inline the completed-once check
    # at the C callback boundary, retaining the Nitpick checks.
    inline = " alwaysinline" if name in ("__npk_once_done", "__npk_whole", "__npk_quick", "__npk_single", "__npk_ordinary", "__npk_paired", "__npk_halves", "__npk_fast_plane") or module == "stdbit" else ""
    print(f'define {scope}{c_ret} @{name}({params(c_args)}) "split-stack" null_pointer_is_valid{inline} {{')
    if name in ("close", "posix_close", "mq_close", "getaddrinfo", "getnameinfo"):
        print("  call void @pthread_testcancel()")
    values = []
    for j, t in enumerate(args):
        if predicate and j == 1:
            values.append(f"i64 {wide_abi.MASKS[predicate]}")
            continue
        i = j - 1 if predicate and j > 1 else j
        if t == "addr":
            print(f"  %addr{i} = ptrtoint ptr %a{i} to i64")
            values.append(f"i64 %addr{i}")
        else:
            values.append(f"{t} %a{i}")
    if name in ("memmove", "wmemmove"):
        print("  %above = icmp ugt ptr %a0, %a1")
        print("  %back = zext i1 %above to i8")
        values.append("i8 %back")
    # Keep module callbacks mapped if they escape their original handle.
    for index in {"atexit": [0], "at_quick_exit": [0], "__cxa_atexit": [0], "__cxa_thread_atexit_impl": [0],
                  "pthread_key_create": [1], "pthread_atfork": [0, 1, 2]}.get(name, ()):
        failure = {"pthread_key_create": 11, "pthread_atfork": 12}.get(name, -1)
        print(f"""  %pin{index} = call i32 @__npk_dl_pin(ptr %a{index})
  %mapped{index} = icmp eq i32 %pin{index}, 0
  br i1 %mapped{index}, label %pinned{index}, label %closing{index}
closing{index}:
  ret i32 {failure}
pinned{index}:""")
    shared_abi.enter(name, context.split())
    for arg in context.split():
        if arg in shared_abi.LOCAL:
            shared_abi.slot(arg)
            values.append(f"ptr %{arg}")
        elif arg == "encoding":
            source = "format_locale" if module in ("render", "syslog") else "mb_cur_max"
            print(f"  %encoding = call i64 @__npk_{source}()")
            values.append("i64 %encoding")
        elif arg == "work":
            size = {"async_io": 16, "execute": 1024, "ipc": 544, "render": 18944, "syslog": 18960, "monetary": 18432, "resolver": 3584, "legacy_db": 3584}.get(module, 12288)
            print(f"  %work = alloca [{size} x i8], align 16")
            print("  %addr = ptrtoint ptr %work to i64")
            values.append("i64 %addr")
        elif arg == "fp":
            print("""  %fp = alloca { i32, i32 }, align 8
  %flags = getelementptr i32, ptr %fp, i64 1
  %mode = call i32 @fegetround()
  store i32 %mode, ptr %fp
  store i32 0, ptr %flags""")
            values.append("ptr %fp")
        elif arg == "waiter":
            print("  %node = alloca { i64, i64, i32 }, align 8")
            print("  %waiter = ptrtoint ptr %node to i64")
            values.append("i64 %waiter")
        elif arg == "current":
            print("  %thread = call ptr @llvm.thread.pointer()")
            values.append("ptr %thread")
        elif arg == "errno":
            if unit in ("core", "language", "finish", "net", "pthreads"):
                print("  %err_tp = call ptr @llvm.thread.pointer()")
                print("  %slot = getelementptr i8, ptr %err_tp, i64 8")
            else:
                print("  %slot = call ptr @__errno_location()")
            values.append("ptr %slot")
        elif arg.startswith("&"):
            values.append(f"i64 ptrtoint (ptr @{arg[1:]} to i64)")
        else:
            values.append(f"ptr @{arg}")
    if name != "__npk_account_release" and {"&pwentry", "&grentry"} & set(context.split()):
        print("  store atomic ptr @__npk_account_release, ptr @__npk_account_hook release, align 8")
    pointer = shared_abi.stream(name, context.split())
    print(f'  %r = call {result} @{symbol}({", ".join(values)}){inline}')
    shared_abi.leave(name, context.split(), pointer)
    print(f"""  %err = extractvalue {result} %r, 1
  %ok = icmp eq i32 %err, 0
  br i1 %ok, label %success, label %failed
success:""")
    if name in ("clock_nanosleep", "sleep", "gethostbyname", "gethostbyname2", "gethostbyaddr"):
        print("  call void @pthread_testcancel()")
    if "fp" in context.split():
        print("""  %exceptions = load i32, ptr %flags
  %any = icmp ne i32 %exceptions, 0
  br i1 %any, label %raise, label %finish
raise:
  call i32 @feraiseexcept(i32 %exceptions)
  br label %finish
finish:""")
    if name in {"getaddrinfo", "getnameinfo", "pthread_cancel", "pthread_setcancelstate", "pthread_setcanceltype", "pthread_testcancel",
                "pthread_join", "thrd_join", "aio_suspend", "__npk_aio_end", "sem_wait", "sem_timedwait", "sem_clockwait",
                "pthread_cond_wait", "pthread_cond_timedwait", "pthread_cond_clockwait",
                "cnd_wait", "cnd_timedwait", "sigtimedwait", "sigwaitinfo", "sigwait", "lockf"}:
        print("""  %status = extractvalue { i32, i32 } %r, 0
  %cancel = icmp eq i32 %status, -4095
  br i1 %cancel, label %unwind, label %normal
unwind:
  call void @pthread_exit(ptr inttoptr (i64 -1 to ptr))
  unreachable
normal:""")
    if ret == "void":
        print("  ret void")
    else:
        print(f"  %value = extractvalue {result} %r, 0")
        if name == "memset_explicit":
            print('  call void asm sideeffect "", "r,~{memory}"(ptr %value)')
        if ret == "addr":
            print("  %p = inttoptr i64 %value to ptr\n  ret ptr %p")
        else:
            print(f"  ret {ret} %value")
    print("failed:")
    if module in ("io", "net"):
        if name in {"read", "write", "__npk_openat", "creat", "__npk_fcntl", "fsync", "fdatasync",
                    "nanosleep", "usleep", "pause", "sigsuspend", "tcdrain", "wait", "waitpid", "wait3", "wait4", "waitid", "msync",
                    "pread", "pwrite", "readv", "writev", "preadv", "pwritev", "preadv2", "pwritev2",
                    "mq_send", "mq_timedsend", "mq_receive", "mq_timedreceive",
                    "msgsnd", "msgrcv", "semop", "semtimedop",
                    "sendmsg", "recvmsg", "sendmmsg", "recvmmsg",
                    "accept", "accept4", "connect", "recv", "send", "recvfrom", "sendto",
                    "poll", "ppoll", "select", "pselect", "epoll_wait", "epoll_pwait", "epoll_pwait2"}:
            print("""  %interrupted = icmp eq i32 %err, -125
  br i1 %interrupted, label %check_cancel, label %publish
check_cancel:
  call void @pthread_testcancel()
  br label %publish
publish:""")
        invalid = "ptr inttoptr (i64 -1 to ptr)" if ret == "addr" else f"{ret} -1"
        print(f"""  %errno = sub i32 0, %err
  %slot = call ptr @__errno_location()
  store i32 %errno, ptr %slot
  ret {invalid}""")
    else:
        print("  call void @npk_trap(i32 %err)\n  unreachable")
    print("}")


def variadic_entries(modules):
    # LLVM 20 rejects split-stack variadic functions. Keep the small C
    # bridge on the caller stack and preserve the checked v function call.
    # LLVM saves the incoming registers and computes the first unnamed
    # slot. exec list forms use internal helpers with the same convention.
    print("declare void @llvm.va_start.p0(ptr)")
    print("declare void @llvm.va_end.p0(ptr)")
    for module in modules:
        for name, sig in SIGNATURES[module].items():
            if module == "execute" and not name.startswith("vexec"):
                continue
            if module == "render" and not name.startswith("v"):
                continue
            types = sig.split(":")[0].split()
            if name.startswith("__npk_c23_v"):
                public = "__npk_c23_" + name.removeprefix("__npk_c23_v")
            else:
                assert name.startswith("v")
                public = name[1:]
            assert types[0] == "i32" and types[-1] == "ptr"
            fixed = params(["ptr" if t == "addr" else t for t in types[1:-1]])
            print(f'''define i32 @{public}({fixed}, ...) null_pointer_is_valid {{
  %ap = alloca {{ i32, i32, ptr, ptr }}, align 16
  call void @llvm.va_start.p0(ptr %ap)
  %rc = call i32 @{name}({fixed}, ptr %ap) noinline
  call void @llvm.va_end.p0(ptr %ap)
  ret i32 %rc
}}''')


def stdbit_entries():
    count_ops = (
        "leading_zeros", "leading_ones", "trailing_zeros", "trailing_ones",
        "first_leading_zero", "first_leading_one", "first_trailing_zero", "first_trailing_one",
        "count_zeros", "count_ones", "bit_width",
    )
    widths = (("uc", "i8", 8, "zeroext "), ("us", "i16", 16, "zeroext "),
              ("ui", "i32", 32, ""), ("ul", "i64", 64, ""))
    for op in count_ops:
        for sfx, ty, bits, ext in widths:
            conv = f"  %x = zext {ty} %a0 to i64\n" if ty != "i64" else ""
            arg = "%x" if ty != "i64" else "%a0"
            print(f'define i32 @stdc_{op}_{sfx}({ty} {ext}%a0) "split-stack" {{\n'
                  f'{conv}  %r = call i32 @__npk_stdc_{op}(i64 {arg}, i32 {bits})\n'
                  f'  ret i32 %r\n}}')
        print(f"@stdc_{op}_ull = alias i32 (i64), ptr @stdc_{op}_ul")
    for sfx, ty, bits, ext in widths:
        conv = f"  %x = zext {ty} %a0 to i64\n" if ty != "i64" else ""
        arg = "%x" if ty != "i64" else "%a0"
        print(f'define zeroext i1 @stdc_has_single_bit_{sfx}({ty} {ext}%a0) "split-stack" {{\n'
              f'{conv}  %r = call i32 @__npk_stdc_has_single_bit(i64 {arg}, i32 {bits})\n'
              f'  %b = icmp ne i32 %r, 0\n  ret i1 %b\n}}')
    print("@stdc_has_single_bit_ull = alias i1 (i64), ptr @stdc_has_single_bit_ul")
    for op in ("bit_floor", "bit_ceil"):
        for sfx, ty, bits, ext in widths:
            conv = f"  %x = zext {ty} %a0 to i64\n" if ty != "i64" else ""
            arg = "%x" if ty != "i64" else "%a0"
            trunc = f"  %out = trunc i64 %r to {ty}\n  ret {ty} %out\n" if ty != "i64" else "  ret i64 %r\n"
            print(f'define {ext}{ty} @stdc_{op}_{sfx}({ty} {ext}%a0) "split-stack" {{\n'
                  f'{conv}  %r = call i64 @__npk_stdc_{op}(i64 {arg}, i32 {bits})\n'
                  f'{trunc}}}')
        print(f"@stdc_{op}_ull = alias i64 (i64), ptr @stdc_{op}_ul")


def error_table():
    messages = ["ptr null"] * 134
    for line in Path("src/x86_64/errors.txt").read_text().splitlines():
        key, text = line.split(" ", 1)
        code = int(key)
        if not text.isascii() or '"' in text or "\\" in text or messages[code] != "ptr null":
            sys.exit(f"invalid errno entry {key}")
        print(f'@msg{code} = private constant [{len(text)+1} x i8] c"{text}\\00"')
        messages[code] = f"ptr @msg{code}"
    if [i for i, p in enumerate(messages) if p == "ptr null"] != [41, 58]:
        sys.exit("unexpected gaps in Linux errno table")
    print(f"@messages = internal constant [134 x ptr] [{', '.join(messages)}]")


def signal_table():
    names = ["ptr null"] * 32
    for line in Path("src/x86_64/signals.txt").read_text().splitlines():
        key, text = line.split(" ", 1)
        code = int(key)
        if not text.isascii() or '"' in text or "\\" in text or code < 1 or code > 31 or names[code] != "ptr null":
            sys.exit(f"invalid signal entry {key}")
        print(f'@sigmsg{code} = private constant [{len(text)+1} x i8] c"{text}\\00"')
        names[code] = f"ptr @sigmsg{code}"
    if any(p == "ptr null" for p in names[1:]):
        sys.exit("missing entry in Linux signal table")
    print(f"@signames = internal constant [32 x ptr] [{', '.join(names)}]")



def standard_streams(ir):
    # Keep the C globals ready even before the first call into the library.
    # stream.initialize() uses this same header and inline buffer for fopen.
    shape = '{ ' + 'i64, ' * 25 + '%"npk.multibyte.State", i64 }'
    if '%"npk.stdio.Position" = type { i64, %"npk.multibyte.State" }' not in ir or \
            '%"npk.multibyte.State" = type { i32, i32 }' not in ir:
        sys.exit("unexpected fpos_t layout")
    print("declare i64 @__npk_mb_cur_max()")
    print("declare i64 @__npk_format_locale()")
    if f'%"npk.stream.Stream" = type {shape}' not in ir:
        sys.exit("unexpected FILE layout")
    if '%"npk.stream.StreamList" = type { i64, i32 }' not in ir:
        sys.exit("unexpected stream list layout")
    print("@streams = internal global { ptr, i32 } { ptr @file0, i32 0 }")
    words = 27  # Includes decoder and owner.
    for fd, name in enumerate(("stdin", "stdout", "stderr")):
        header = ["i64 0"] * words
        header[0] = f"i64 {fd}"
        header[1] = "i64 1" if not fd else "i64 2"
        if fd < 2:
            header[2] = f"i64 ptrtoint (ptr @file{fd + 1} to i64)"
        header[4] = f"i64 ptrtoint (ptr getelementptr (i8, ptr @file{fd}, i64 {8 * words}) to i64)"
        header[5] = "i64 4096"
        header[6] = ("i64 -1", "i64 -1", "i64 2")[fd]
        print(f"@file{fd} = internal global {{ [{words} x i64], [4096 x i8] }} "
              f"{{ [{words} x i64] [{', '.join(header)}], [4096 x i8] zeroinitializer }}")
        print(f"@{name} = global ptr @file{fd}")
    print("@getwc = alias i32 (ptr), ptr @fgetwc")
    print("@putwc = alias i32 (i32, ptr), ptr @fputwc")
    print("@getc = alias i32 (ptr), ptr @fgetc")
    print("@putc = alias i32 (i32, ptr), ptr @fputc")
    print("@ftello = alias i64 (ptr), ptr @ftell")
    print("@fseeko = alias i32 (ptr, i64, i32), ptr @fseek")


def sysconf_values():
    """One answer for every _SC_ name in unistd.h. MEASURE is found at run time."""
    MEASURE, UNKNOWN, POSIX = -2, -3, 202405
    groups = {
        POSIX: "ADVISORY_INFO ASYNCHRONOUS_IO BARRIERS CLOCK_SELECTION CPUTIME DEVICE_CONTROL FSYNC IPV6 MAPPED_FILES "
               "MEMLOCK MEMLOCK_RANGE MEMORY_PROTECTION MESSAGE_PASSING MONOTONIC_CLOCK PRIORITY_SCHEDULING RAW_SOCKETS "
               "READER_WRITER_LOCKS REALTIME_SIGNALS SEMAPHORES SHARED_MEMORY_OBJECTS SPAWN SPIN_LOCKS SYNCHRONIZED_IO "
               "THREADS THREAD_ATTR_STACKADDR THREAD_ATTR_STACKSIZE THREAD_CPUTIME THREAD_PRIORITY_SCHEDULING "
               "THREAD_SAFE_FUNCTIONS TIMEOUTS TIMERS VERSION 2_VERSION 2_C_BIND",
        1: "JOB_CONTROL SAVED_IDS REGEXP SHELL V7_LP64_OFF64 V8_LP64_OFF64 XOPEN_UNIX XOPEN_SHM XOPEN_ENH_I18N",
        # Options the library lacks, utilities it does not provide, and limits it does not set.
        -1: "PRIORITIZED_IO SPORADIC_SERVER THREAD_PRIO_INHERIT THREAD_PRIO_PROTECT THREAD_PROCESS_SHARED "
            "THREAD_ROBUST_PRIO_INHERIT THREAD_ROBUST_PRIO_PROTECT THREAD_SPORADIC_SERVER TYPED_MEMORY_OBJECTS "
            "V7_ILP32_OFF32 V7_ILP32_OFFBIG V7_LPBIG_OFFBIG V8_ILP32_OFF32 V8_ILP32_OFFBIG V8_LPBIG_OFFBIG "
            "2_CHAR_TERM 2_C_DEV 2_FORT_RUN 2_LOCALEDEF 2_SW_DEV 2_UPE "
            "XOPEN_CRYPT XOPEN_REALTIME XOPEN_REALTIME_THREADS XOPEN_UUCP "
            "ATEXIT_MAX MQ_OPEN_MAX SEM_NSEMS_MAX SS_REPL_MAX THREAD_THREADS_MAX TIMER_MAX",
        MEASURE: "ARG_MAX CHILD_MAX OPEN_MAX SIGQUEUE_MAX NPROCESSORS_CONF NPROCESSORS_ONLN PHYS_PAGES AVPHYS_PAGES "
                 "MINSIGSTKSZ SIGSTKSZ",
    }
    known = {name: value for value, names in groups.items() for name in names.split()}
    known |= dict(XOPEN_VERSION=800, CLK_TCK=100, GETGR_R_SIZE_MAX=4096, GETPW_R_SIZE_MAX=4096, NSIG="NSIG_MAX",
                  THREAD_DESTRUCTOR_ITERATIONS="PTHREAD_DESTRUCTOR_ITERATIONS", THREAD_KEYS_MAX="PTHREAD_KEYS_MAX",
                  THREAD_STACK_MIN="PTHREAD_STACK_MIN")
    limits = {}
    for header in ("limits", "bits/pthread"):
        for name, value in re.findall(r"#define (\w+) (\w+)\n", Path(f"include/{header}.h").read_text()):
            limits[name] = value
    def limit(name):
        while not str(name).isdigit():
            name = limits[name]
        return int(name)
    table = [UNKNOWN] * 307
    for name, number in re.findall(r"#define _SC_(\w+) (\d+)\n", Path("include/unistd.h").read_text()):
        table[int(number)] = known[name] if isinstance(known.get(name), int) else limit(known.get(name, name))
    return table


def emit(unit, ir):
    print('target triple = "x86_64-unknown-linux-gnu"')
    print('declare void @npk_trap(i32) noreturn')
    print('declare ptr @__errno_location()')
    if unit == "net":
        if ('%"npk.net.Interval" = type { i64, i64 }' not in ir or
                '%"npk.net.MaskArg" = type { ptr, i64 }' not in ir):
            sys.exit("unexpected network wait layout")
    if unit in ("io", "net", "core"):
        print("declare void @pthread_testcancel()")
    if unit in ("core", "va_probe") and '%"npk.args.Args" = type { i32, i32, i64, i64 }' not in ir:
        sys.exit("unexpected SysV va_list layout")
    shared_abi.declarations(unit, SIGNATURES["multibyte"])
    modules = ["io", "vdso"] if unit == "io" else [unit]
    if unit == "io":
        # off_t and off64_t have the same representation on this target.
        for op in ("pread", "pwrite"):
            print(f"@{op}64 = alias i64 (i32, ptr, i64, i64), ptr @{op}")
            print(f"@{op}v64 = alias i64 (i32, ptr, i32, i64), ptr @{op}v")
            print(f"@{op}v64v2 = alias i64 (i32, ptr, i32, i64, i32), ptr @{op}v2")
        print("@creat64 = alias i32 (ptr, i32), ptr @creat")
        print("@stat64 = alias i32 (ptr, ptr), ptr @stat")
        print("@lstat64 = alias i32 (ptr, ptr), ptr @lstat")
        print("@fstat64 = alias i32 (i32, ptr), ptr @fstat")
        print("@fstatat64 = alias i32 (i32, ptr, ptr, i32), ptr @fstatat")
        print("@lseek64 = alias i64 (i32, i64, i32), ptr @lseek")
        print("@truncate64 = alias i32 (ptr, i64), ptr @truncate")
        print("@ftruncate64 = alias i32 (i32, i64), ptr @ftruncate")
        print("@mmap64 = alias ptr (ptr, i64, i32, i32, i32, i64), ptr @mmap")
        print("@getrlimit64 = alias i32 (i32, ptr), ptr @getrlimit")
        print("@setrlimit64 = alias i32 (i32, ptr), ptr @setrlimit")
        print("@prlimit64 = alias i32 (i32, i32, ptr, ptr), ptr @prlimit")
    if unit == "net":
        modules.append("inet")
        print("declare ptr @llvm.thread.pointer()")
        print("@ntoa = internal thread_local(initialexec) global [16 x i8] zeroinitializer")
        print("@in6addr_any = constant [16 x i8] zeroinitializer, align 4")
        print("@in6addr_loopback = constant [16 x i8] [" + "i8 0, " * 15 + "i8 1], align 4")
        print("@ntohs = alias i16 (i16), ptr @htons")
        print("@ntohl = alias i32 (i32), ptr @htonl")
    if unit == "trans":
        modules.append("quick")
    if unit == "advanced":
        modules += ["ordinary", "paired", "bessel"]
    if unit == "language":
        modules = ["locales", "multibyte", "wide", "calendar", "dates", "getdate", "wnumbers", "monetary"]
        if '%"npk.locales.LocaleState" = type { i64, i64 }' not in ir:
            sys.exit("unexpected locale state layout")
        if '%"npk.multibyte.State" = type { i32, i32 }' not in ir:
            sys.exit("unexpected mbstate_t layout")
        if '%"npk.args.Args" = type { i32, i32, i64, i64 }' not in ir:
            sys.exit("unexpected SysV va_list layout")
        print("declare void @llvm.va_start.p0(ptr)")
        print("declare void @llvm.va_end.p0(ptr)")
        print("@environ = external global ptr")
        print("""define double @difftime(i64 %end, i64 %start) {
  %later = icmp sge i64 %end, %start
  %a = sub i64 %end, %start
  %b = sub i64 %start, %end
  %n = select i1 %later, i64 %a, i64 %b
  %abs = uitofp i64 %n to double
  %negative = fneg double %abs
  %diff = select i1 %later, double %abs, double %negative
  ret double %diff
}""")
        if '%"npk.calendar.TM" = type { ' + "i32, " * 10 + 'i64, i64 }' not in ir:
            sys.exit("unexpected struct tm layout")
        print("@zone = internal global [9216 x i64] zeroinitializer")
        # Weak because strict ISO C leaves these names to the program.
        print("@tzname = weak global [2 x ptr] [ptr @universal, ptr @universal]")
        print("@timezone = weak global i64 0")
        print("@daylight = weak global i32 0")
        print("@getdate_err = weak global i32 0")
        print("@getdate_tm = internal global [56 x i8] zeroinitializer, align 8")
        print('@datemsk_key = internal constant [8 x i8] c"DATEMSK\\00"')
        print(r'@tzkey = internal constant [18 x i8] c"TZ\00/etc/localtime\00"')
        # gmtime says GMT, a zone that TZ leaves empty or unknown is UTC.
        print(r'@utc = internal constant [4 x i8] c"GMT\00"')
        print(r'@universal = internal constant [4 x i8] c"UTC\00"')
        words = ("Sunday Monday Tuesday Wednesday Thursday Friday Saturday "
                 "January February March April May June July August September October November December AM PM")
        templates = ["%Y-%m-%d", "%H:%M:%S", "%H:%M", "%m/%d/%y",
                     "%a %b %e %H:%M:%S %Y", "%I:%M:%S %p", "%a %b %e %H:%M:%S %Y\n"]
        data = b"".join(w.encode().ljust(16, b"\0") for w in words.split())
        data += b"".join(t.encode().ljust(32, b"\0") for t in templates)
        encoded = "".join(f"\\{b:02X}" for b in data)
        print(f'@dates = internal constant [{len(data)} x i8] c"{encoded}"')
        locale_abi.tables(words.split())
        wide_abi.tables()
    if unit == "core":
        modules = ["core", "resolver", "legacy_db", "accounts", "convert", "regex", "words", "heap", "env", "wstrings", "text", "files", "stdio", "wio", "extended", "render", "scan",
                   "diagnostics", "directory", "walk", "match", "expand", "clocks",
                   "signals", "execute", "spawn", "resources", "posix",
                   "search", "syslog", "fmtmsg", "intl"]
        for struct, shape in {
            "walk.WalkState": ", ".join(["i64"] * 16),
            "words.Words": "i64, i64, i64",
            "regex_code.Program": "i64, i64, i64, i64",
            "accounts.Group": "i64, i64, i32, i64",
            "accounts.Database": "i64, i64",
            "accounts.Entry": "i64, i64, i32, i32, i64, i64, i64",
            "legacy_db.DbCursor": "i64, i64",
            "search.HTable": "i64, i64, i64",
            "syslog.LogState": "i64, i32, i32, i32, i32",
            "intl.IntlState": "i64, i64, i64, i64, i64",
            "resolver.Info": "i32, i32, i32, i32, i32, i64, i64, i64",
            "spawn.Attributes": "i32, i32, i64, i64, i32, i32",
            "spawn.Actions": "i64, i64, i64",
            "spawn.Action": "i64, i64, i32, i32, i32, i32, i32",
            "launch.Launch": ", ".join(["i64"] * 17) + ", [5 x i64], i32, i32",
            "expand.Paths": "i64, i64, i64, i32, i32, i64, i64, i64, i64, i64",
            "expand.Cursor": 'i64, ' * 16 + '%"npk.expand.Paths", %"npk.expand.Paths", [18 x i64]',
        }.items():
            if f'%"npk.{struct}" = type {{ {shape} }}' not in ir:
                sys.exit(f"unexpected layout for {struct}")
        def db_table(name, rows, width=64, linkage="internal"):
            data = b"".join(row.encode().ljust(width, b"\0") for row in rows)
            assert all(len(row.encode()) < width for row in rows)
            encoded = "".join(f"\\{b:02X}" for b in data)
            print(f'@{name} = {linkage} constant [{len(data)} x i8] c"{encoded}"')
        # Bytes below 128 are invariant. Undefined mappings use a non-scalar.
        mappings = []
        for codec in ("cp1252", "iso8859_15", "iso8859_2", "cp1251", "koi8_r"):
            for byte in range(128, 256):
                try:
                    scalar = ord(bytes([byte]).decode(codec))
                except UnicodeDecodeError:
                    scalar = 0x110000
                mappings.append(scalar)
        # Reverse pages follow, sorted by scalar with the byte in the low bits.
        for page in range(0, 640, 128):
            mappings += sorted(scalar << 8 | 128 + i for i, scalar in enumerate(mappings[page:page+128]))
        mappings = [f"i32 {value}" for value in mappings]
        print(f"@codepages = internal constant [{len(mappings)} x i32] [{', '.join(mappings)}]")
        db_table("regex_errors", ["Success", "No match", "Invalid regular expression",
                 "Invalid collating element", "Invalid character class", "Trailing backslash",
                 "Invalid back reference", "Unmatched bracket", "Unmatched parenthesis",
                 "Unmatched brace", "Invalid repetition bounds", "Invalid range",
                 "Regular expression resource limit", "Invalid repetition", "Unknown error"])
        db_table("home_key", ["HOME"], 8)
        db_table("ifs_key", ["IFS"], 8)
        db_table("signal_names", ["EXIT"] + "HUP INT QUIT ILL TRAP ABRT BUS FPE KILL USR1 SEGV USR2 PIPE ALRM TERM "
                 "STKFLT CHLD CONT STOP TSTP TTIN TTOU URG XCPU XFSZ VTALRM PROF WINCH IO PWR SYS POLL".split(), 8)
        db_table("logname_key", ["LOGNAME"], 8)
        db_table("posix_key", ["POSIXLY_CORRECT"], 16)
        db_table("msgverb_key", ["MSGVERB"], 8)
        db_table("intl_defaults", ["messages", "/usr/share/locale", "/usr/share/locale/%L/LC_MESSAGES/%N.cat:"
                                   "/usr/share/locale/%l/LC_MESSAGES/%N.cat"], 96)
        print("@intl_default_dir = internal alias [96 x i8], ptr getelementptr (i8, ptr @intl_defaults, i64 96)")
        db_table("intl_keys", ["LANGUAGE", "LANG", "NLSPATH", *locale_abi.CATEGORIES, "C"], 16)
        print("@htab = internal global { i64, i64, i64 } zeroinitializer")
        print("@log_state = internal global { i64, i32, i32, i32, i32 } zeroinitializer")
        print("@intl_state = internal global { i64, i64, i64, i64, i64 } zeroinitializer")
        db_table("__npk_proto_path", ["/etc/protocols"], 32, "weak hidden")
        db_table("__npk_net_path", ["/etc/networks"], 32, "weak hidden")
        for name in ("hostdb", "servdb", "protodb", "netdb_cur"):
            print(f"@{name} = internal global {{ i64, i64 }} zeroinitializer")
        print("@dbproto = internal thread_local(initialexec) global [1024 x i8] zeroinitializer, align 8")
        print("@dbnet = internal thread_local(initialexec) global [1024 x i8] zeroinitializer, align 8")
        print('@devtty = internal constant [9 x i8] c"/dev/tty\\00"')
        print("@tmpnam_buf = internal global [20 x i8] zeroinitializer")
        print("@tmpnam_seq = internal global i32 0, align 4")
        print("@sigbuf = internal thread_local(initialexec) global [32 x i8] zeroinitializer")
        print("@ttybuf = internal thread_local(initialexec) global [256 x i8] zeroinitializer")
        print("@ptsbuf = internal thread_local(initialexec) global [32 x i8] zeroinitializer")
        print("@loginbuf = internal thread_local(initialexec) global [256 x i8] zeroinitializer")
        db_table("__npk_passwd_path", ["/etc/passwd"], 32, "weak hidden")
        db_table("__npk_group_path", ["/etc/group"], 32, "weak hidden")
        db_table("__npk_log_path", ["/dev/log"], 32, "weak hidden")
        db_table("__npk_console_path", ["/dev/console"], 32, "weak hidden")
        for name in ("pwdb", "grdb"):
            print(f"@{name} = internal global {{ i64, i64 }} zeroinitializer")
        # Thread exit calls the hook. Programs without these lookups leave it
        # empty and need none of the storage.
        print("@__npk_account_hook = hidden global ptr null, align 8")
        print("@grentry = internal thread_local(initialexec) global [4144 x i8] zeroinitializer, align 8")
        print("@pwentry = internal thread_local(initialexec) global [4160 x i8] zeroinitializer, align 8")
        db_table("__npk_dbpaths", ["/etc/hosts", "/etc/services", "/etc/resolv.conf"], 32, "weak hidden")
        db_table("gai_errors", ["Success", "Invalid flags", "Name or service not known",
                 "Temporary failure in name resolution", "Non-recoverable failure in name resolution",
                 "No address associated with hostname", "Address family not supported",
                 "Socket type not supported", "Service not supported for socket type",
                 "Address family not supported for hostname", "Memory allocation failure",
                 "System error", "Argument buffer overflow", "Unknown error"])
        db_table("host_errors", ["Unknown resolver error", "Unknown host", "Temporary lookup failure",
                 "Non-recoverable lookup failure", "No address for host"])
        print("@dbhost = internal thread_local(initialexec) global [1792 x i8] zeroinitializer, align 8")
        print("@dbserv = internal thread_local(initialexec) global [1088 x i8] zeroinitializer, align 8")
        print("@db_herr = internal thread_local(initialexec) global i32 0")
        print("define ptr @__h_errno_location() { ret ptr @db_herr }")
        print("declare void @pthread_exit(ptr) noreturn")
        print("@dot = internal global [2 x i8] [i8 46, i8 0]")
        if '%"npk.directory.Directory" = type { i64, i64, i64, i64 }' not in ir:
            sys.exit("unexpected DIR layout")
        print("@optarg = global ptr null")
        print("@optind = global i32 1")
        print("@opterr = global i32 1")
        print("@optopt = global i32 63")
        print("@optreset = global i32 0")
        print("@optpos = internal global i64 0")
        print("@optskip = internal global i32 0")
        print("@npk_handlers = external global [65 x ptr]")
        print("declare void @npk_deliver()")
        print("declare void @npk_restore()")
        if '%"npk.execute.ShellState" = type { i64, i64, [4 x i64], [4 x i64] }' not in ir:
            sys.exit("unexpected system signal layout")
        print("@shells = internal global [10 x i64] zeroinitializer")
        print(r'@shell = internal constant [33 x i8] c"/bin/sh\00-c\00PATH\00/bin:/usr/bin\00--\00"')
        standard_streams(ir)
        error_table()
        signal_table()
        if '%"npk.files.Errors" = type { i32, i32 }' not in ir:
            sys.exit("unexpected errno layout")
        print("@environ = external global ptr")
        print("@__npk_secure = external global i32")
        print("@__npk_signal_frame = external global i64")
        values = sysconf_values()
        print(f"@sysconf_values = internal constant [{len(values)} x i64] [" +
              ", ".join(f"i64 {v}" for v in values) + "]")
        for struct, shape in {"Owned": "i64, i64", "Environment": "i64, i64, i64"}.items():
            if f'%"npk.env.{struct}" = type {{ {shape} }}' not in ir:
                sys.exit(f"unexpected environment layout for {struct}")
        print("@envstate = internal global { i64, i64, i64 } zeroinitializer")
        for struct, shape in {"Heap": "{ [32 x i64], i64, i64, i32, i32, i64, [4 x i64], i64, [24 x i64], [24 x i32] }",
                              "Block": "{ i64, i64, i64, i64 }",
                              "Links": "{ i64, i64 }"}.items():
            if f'%"npk.heap.{struct}" = type {shape}' not in ir:
                sys.exit(f"unexpected heap layout for {struct}")
        print("@heap = internal global { [32 x i64], i64, i64, i32, i32, i64, [4 x i64], i64, [24 x i64], [24 x i32] } "
              "{ [32 x i64] zeroinitializer, i64 0, i64 0, i32 0, i32 0, "
              "i64 ptrtoint (ptr getelementptr (i32, ptr @__npk_shared, i64 3) to i64), [4 x i64] zeroinitializer, i64 0, "
              "[24 x i64] zeroinitializer, [24 x i32] zeroinitializer }")
    if unit == "util":
        modules = ["util", "order", "stdbit", "prng"]
        for struct, shape in {"Rand48": "i64, i64, i64, [3 x i16]",
                              "Feedback": "i64, i64, i64, i64, i64, i64, i32, i32"}.items():
            if f'%"npk.prng.{struct}" = type {{ {shape} }}' not in ir:
                sys.exit(f"unexpected layout for prng.{struct}")
        print("@rand48 = internal global { i64, i64, i64, [3 x i16] } "
              "{ i64 0, i64 25214903917, i64 11, [3 x i16] zeroinitializer }")
        print("@feedback = internal global { i64, i64, i64, i64, i64, i64, i32, i32 } zeroinitializer")
        print("@feedback_table = internal global [32 x i32] zeroinitializer")
        print("@radix64 = internal global [8 x i8] zeroinitializer")
        if '%"npk.order.Order" = type { i64, i64, i64, i64, i64, i64, i64 }' not in ir:
            sys.exit("unexpected comparison state layout")
        print("@seed = internal global i32 1")
    if unit == "pthreads":
        print("declare void @__npk_cancel_signal()")
        print("declare hidden void @__npk_identity_signal()")
        print("@__npk_identity_change = external hidden global [5 x i64]")
        print("declare void @npk_restore()")
        modules = ["tls", "modules", "lifecycle", "thread_lock", "thread_cancel", "thread_attr", "thread_keys", "thread_once", "thread_mutex", "thread_cond",
                   "thread_rw", "thread_barrier", "ipc", "async_io", "timers", "thread_sem", "thread_c", "thread_atomic", "pthreads"]
        for suffix, sig in (("init", "ptr"), ("destroy", "ptr"),
                            ("setpshared", "ptr, i32"), ("getpshared", "ptr, ptr")):
            print(f"@pthread_barrierattr_{suffix} = alias i32 ({sig}), ptr @pthread_rwlockattr_{suffix}")
        for struct, shape in {
            "modules.Request": "i64, i64, i64, i64, i64, i64, i64",
            "async_io.Engine": "i32, i32, i32, [64 x i32], [64 x i64], [64 x i64]",
            "async_io.AioRequest": 'i32, i32, i32, i32, i64, i64, %"npk.ipc.Event", [4 x i64], i64, i32, i32, i64, i64, i64, i64',
            "ipc.Event": "i64, i32, i32, i64, i64",
            "ipc.Listener": "i32, i32, i64, i64",
            "ipc.Names": "i32, i32, [1024 x i64]",
            "pthreads.Hooks": "i64, [384 x i64]",
            "identity.Change": "i64, i64, i64, i64, i32, i32",
            "timers.Timer": "i32, i32, i32, i32, i64, i64, [5 x i64]",
            "thread_lock.Shared": "i32, i32, i32, i32",
            "pthreads.Registry": "i32, i32, i64, i64, i64, [256 x i64]",
            "thread_attr.Attr": "i64, i64, i64, i32, i32, i32, i32",
            "thread_keys.KeyTable": "i32, i32, [1024 x i64], [1024 x i64]",
            "thread_keys.Bindings": "[1024 x i64], [1024 x i64]",
            "thread_keys.Cursor": "i64, i64, i64",
            "thread_once.Frame": "i64, i64, i64",
            "thread_mutex.MutexState": "i64, i32, i32, i64, i64, i32",
            "thread_mutex.Deadline": "i64, i64",
            "thread_cond.Condition": "i32, i32, i64, i64, i32, i32",
            "thread_rw.RW": "i32, i32",
            "thread_barrier.BarrierState": "i32, i32, i32, i32",
            "thread_sem.Semaphore": "i64, i32, i32",
            "thread_cond.Waiter": "i64, i64, i32",
        }.items():
            if f'%"npk.{struct}" = type {{ {shape} }}' not in ir:
                sys.exit(f"unexpected pthread layout for {struct}")
        print('@hooks = internal global { i64, [384 x i64] } zeroinitializer, section ".bss.npk.hooks"')
        print("@engine = internal global { i32, i32, i32, [64 x i32], [64 x i64], [64 x i64] } zeroinitializer")
        print("@names = internal global { i32, i32, [1024 x i64] } zeroinitializer")
        print("@registry = internal global { i32, i32, i64, i64, i64, [256 x i64] } zeroinitializer")
        print("@keys = internal global { i32, i32, [1024 x i64], [1024 x i64] } zeroinitializer")
        for struct, shape in {
            "Image": "i64, i64, i64, i64, i64, i64",
            "Thread": "i64, i32, i32, i32, i32, " + "i64, " * 9 + "i32, i32, " + "i64, " * 7 + "i32, i32, i32, i32, [34 x i64]",
            "Page": "i64, i64, [510 x i64]",
        }.items():
            if f'%"npk.tls.{struct}" = type {{ {shape} }}' not in ir:
                sys.exit(f"unexpected TLS layout for {struct}")
        print("@tls_image = internal global [6 x i64] zeroinitializer")
        print("@link_maps = internal global [320 x i64] zeroinitializer")
        print("declare ptr @llvm.thread.pointer()")
    if unit == "finish":
        print("declare i32 @__npk_dl_pin(ptr)")
        if '%"npk.finish.Handlers" = type { i64, i64, [510 x i64] }' not in ir:
            sys.exit("unexpected exit list layout")
        for name in ("normal", "quick"):
            print(f"@{name} = internal global {{ i64, i64, [510 x i64] }} zeroinitializer")
        print("@exit_owner = internal global i64 0")
    if unit == "numbers":
        for prefix in ("", "__npk_binary_"):
            a, b = ("long", "ulong") if prefix else ("strtol", "strtoul")
            for alias, target in (("strtoll", a), ("strtoimax", a), ("strtoull", b), ("strtoumax", b)):
                print(f"@{prefix}{alias} = alias i64 (ptr, ptr, i32), ptr @{prefix}{target}")
        print("@strtoll_l = alias i64 (ptr, ptr, i32, ptr), ptr @strtol_l")
        print("@strtoull_l = alias i64 (ptr, ptr, i32, ptr), ptr @strtoul_l")
        print("@atoll = alias i64 (ptr), ptr @atol")
    if unit == "language":
        for prefix in ("", "__npk_binary_"):
            for alias, target in (("wcstoll", "wcstol"), ("wcstoimax", "wcstol"),
                                  ("wcstoull", "wcstoul"), ("wcstoumax", "wcstoul")):
                print(f"@{prefix}{alias} = alias i64 (ptr, ptr, i32), ptr @{prefix}{target}")
        print("@wcstoll_l = alias i64 (ptr, ptr, i32, ptr), ptr @wcstol_l")
        print("@wcstoull_l = alias i64 (ptr, ptr, i32, ptr), ptr @wcstoul_l")
    if unit in ("math", "real_input", "core", "language", "trans", "advanced"):
        if '%"npk.binary.FP" = type { i32, i32 }' not in ir:
            sys.exit("unexpected floating environment layout")
        print("declare i32 @fegetround()")
        print("declare i32 @feraiseexcept(i32)")
    for module in modules:
        for name, sig in SIGNATURES[module].items():
            wrapper(unit, module, name, sig, ir)
            if name in shared_abi.UNLOCKED:
                wrapper(unit, module, name, sig, ir, unlocked=True)
            if name in ("iswctype", "iswctype_l"):
                for predicate in wide_abi.MASKS:
                    wrapper(unit, module, name, sig, ir, predicate=predicate)
            if locale_abi.invariant(module, name):
                wrapper(unit, module, name, sig, ir, explicit_locale=True)
    if unit == "core":
        print("""define internal void @__npk_stream_lock(ptr %f) alwaysinline "split-stack" null_pointer_is_valid {
  %tp = call ptr @llvm.thread.pointer()
  %r = call { i32, i32 } @npk.stdio.c_flockfile(ptr %f, ptr %tp, ptr @__npk_shared)
  ret void
}
define internal void @__npk_stream_unlock(ptr %f) alwaysinline "split-stack" null_pointer_is_valid {
  %tp = call ptr @llvm.thread.pointer()
  %r = call { i32, i32 } @npk.stdio.c_funlockfile(ptr %f, ptr %tp, ptr @__npk_shared)
  ret void
}""")
    if unit == "trans":
        import trans_abi
        trans_abi.emit()
    if unit == "advanced":
        import advanced_abi
        advanced_abi.emit()
    if unit == "math":
        import math_abi
        math_abi.emit()
    if unit == "core":
        variadic_entries(["render", "scan", "execute"])
    if unit in ("real_input", "language"):
        import math_abi
        math_abi.conversions(wide=unit == "language")
    if unit == "language":
        print("""define i64 @strfmon(ptr %a0, i64 %a1, ptr %a2, ...) null_pointer_is_valid {
  %ap = alloca { i32, i32, ptr, ptr }, align 16
  call void @llvm.va_start.p0(ptr %ap)
  %rc = call i64 @__npk_vstrfmon(ptr %a0, i64 %a1, ptr %a2, ptr %ap) noinline
  call void @llvm.va_end.p0(ptr %ap)
  ret i64 %rc
}
define i64 @strfmon_l(ptr %a0, i64 %a1, ptr %a2, ptr %a3, ...) null_pointer_is_valid {
  %ap = alloca { i32, i32, ptr, ptr }, align 16
  call void @llvm.va_start.p0(ptr %ap)
  %rc = call i64 @__npk_vstrfmon_l(ptr %a0, i64 %a1, ptr %a2, ptr %a3, ptr %ap) noinline
  call void @llvm.va_end.p0(ptr %ap)
  ret i64 %rc
}""")
    if unit == "pthreads":
        print(Path("src/x86_64/ipc.ll").read_text())
        print(Path("src/x86_64/async_io.ll").read_text())
        print(Path("src/x86_64/timers.ll").read_text())
        print(Path("src/x86_64/modules.ll").read_text())
        print(Path("src/x86_64/tls.ll").read_text())
        print(Path("src/x86_64/atomic.ll").read_text())
    if unit == "util":
        stdbit_entries()
    if unit in {"bytes", "strings"}:
        print(Path(f"src/x86_64/{unit}_simd.ll").read_text())
    if unit in {"util", "finish", "io", "core", "pthreads"}:
        print(Path(f"src/x86_64/{unit}.ll").read_text())


if __name__ == "__main__":
    emit(sys.argv[1], set(Path(sys.argv[2]).read_text().splitlines()))
