#define _GNU_SOURCE
#include <cpio.h>
#include <devctl.h>
#include <dirent.h>
#include <dlfcn.h>
#include <endian.h>
#include <errno.h>
#include <fcntl.h>
#include <fmtmsg.h>
#include <getopt.h>
#include <glob.h>
#include <libintl.h>
#include <locale.h>
#include <monetary.h>
#include <net/if.h>
#include <netdb.h>
#include <netinet/in.h>
#include <nl_types.h>
#include <search.h>
#include <signal.h>
#include <spawn.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/ioctl.h>
#include <sys/ipc.h>
#include <sys/mman.h>
#include <sys/msg.h>
#include <sys/resource.h>
#include <sys/sem.h>
#include <sys/shm.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <syslog.h>
#include <tar.h>
#include <time.h>
#include <unistd.h>
#include <utmpx.h>

#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); _exit(1); } } while (0)

/* Layout invariants matching Linux x86-64 ABI */
_Static_assert(sizeof(glob_t) == 72 && sizeof(glob64_t) == 72, "glob_t size");
_Static_assert(sizeof(struct stat64) == sizeof(struct stat), "stat64 size");
_Static_assert(sizeof(struct dirent64) == sizeof(struct dirent), "dirent64 size");
_Static_assert(sizeof(struct statvfs64) == sizeof(struct statvfs), "statvfs64 size");
_Static_assert(sizeof(struct rlimit64) == sizeof(struct rlimit), "rlimit64 size");
_Static_assert(sizeof(struct ipc_perm) == 48, "ipc_perm size");
_Static_assert(sizeof(struct msqid_ds) == 120, "msqid_ds size");
_Static_assert(sizeof(struct semid_ds) == 104, "semid_ds size");
_Static_assert(sizeof(struct shmid_ds) == 112, "shmid_ds size");
_Static_assert(sizeof(struct sembuf) == 6, "sembuf size");
_Static_assert(sizeof(struct protoent) == 24 && sizeof(struct netent) == 24, "netdb structs");
_Static_assert(sizeof(struct if_nameindex) == 16 && IF_NAMESIZE == 16, "if_nameindex");
_Static_assert(sizeof(struct utmpx) == 384, "utmpx size");
_Static_assert(sizeof(Dl_info) == 32, "Dl_info size");
_Static_assert(sizeof(ENTRY) == 16, "ENTRY size");
_Static_assert(sizeof(key_t) == 4 && sizeof(timer_t) == 8, "types");

static void check_option_groups(void)
{
    /* Supported POSIX.1-2024 option groups: header macros agree with sysconf */
    CHECK(_POSIX_VERSION == 202405L && sysconf(_SC_VERSION) == _POSIX_VERSION);
    CHECK(_POSIX2_VERSION == 202405L && sysconf(_SC_2_VERSION) == _POSIX2_VERSION);
    CHECK(_POSIX2_C_BIND == 202405L && sysconf(_SC_2_C_BIND) == _POSIX2_C_BIND);
    CHECK(_POSIX_JOB_CONTROL == 1 && sysconf(_SC_JOB_CONTROL) == 1);
    CHECK(_POSIX_SAVED_IDS == 1 && sysconf(_SC_SAVED_IDS) == 1);
    CHECK(_POSIX_REGEXP == 1 && sysconf(_SC_REGEXP) == 1);
    CHECK(_POSIX_SHELL == 1 && sysconf(_SC_SHELL) == 1);
    CHECK(_POSIX_REALTIME_SIGNALS == 202405L && sysconf(_SC_REALTIME_SIGNALS) == 202405L);
    CHECK(_POSIX_PRIORITY_SCHEDULING == 202405L && sysconf(_SC_PRIORITY_SCHEDULING) == 202405L);
    CHECK(_POSIX_ASYNCHRONOUS_IO == 202405L && sysconf(_SC_ASYNCHRONOUS_IO) == 202405L);
    CHECK(_POSIX_FSYNC == 202405L && sysconf(_SC_FSYNC) == 202405L);
    CHECK(_POSIX_MAPPED_FILES == 202405L && sysconf(_SC_MAPPED_FILES) == 202405L);
    CHECK(_POSIX_MEMLOCK == 202405L && sysconf(_SC_MEMLOCK) == 202405L);
    CHECK(_POSIX_MEMLOCK_RANGE == 202405L && sysconf(_SC_MEMLOCK_RANGE) == 202405L);
    CHECK(_POSIX_MEMORY_PROTECTION == 202405L && sysconf(_SC_MEMORY_PROTECTION) == 202405L);
    CHECK(_POSIX_MESSAGE_PASSING == 202405L && sysconf(_SC_MESSAGE_PASSING) == 202405L);
    CHECK(_POSIX_SEMAPHORES == 202405L && sysconf(_SC_SEMAPHORES) == 202405L);
    CHECK(_POSIX_SHARED_MEMORY_OBJECTS == 202405L && sysconf(_SC_SHARED_MEMORY_OBJECTS) == 202405L);
    CHECK(_POSIX_THREADS == 202405L && sysconf(_SC_THREADS) == 202405L);
    CHECK(_POSIX_THREAD_SAFE_FUNCTIONS == 202405L && sysconf(_SC_THREAD_SAFE_FUNCTIONS) == 202405L);
    CHECK(_POSIX_THREAD_ATTR_STACKADDR == 202405L && sysconf(_SC_THREAD_ATTR_STACKADDR) == 202405L);
    CHECK(_POSIX_THREAD_ATTR_STACKSIZE == 202405L && sysconf(_SC_THREAD_ATTR_STACKSIZE) == 202405L);
    CHECK(_POSIX_THREAD_PRIORITY_SCHEDULING == 202405L && sysconf(_SC_THREAD_PRIORITY_SCHEDULING) == 202405L);
    CHECK(_POSIX_BARRIERS == 202405L && sysconf(_SC_BARRIERS) == 202405L);
    CHECK(_POSIX_CLOCK_SELECTION == 202405L && sysconf(_SC_CLOCK_SELECTION) == 202405L);
    CHECK(_POSIX_MONOTONIC_CLOCK == 202405L && sysconf(_SC_MONOTONIC_CLOCK) == 202405L);
    CHECK(_POSIX_READER_WRITER_LOCKS == 202405L && sysconf(_SC_READER_WRITER_LOCKS) == 202405L);
    CHECK(_POSIX_SPAWN == 202405L && sysconf(_SC_SPAWN) == 202405L);
    CHECK(_POSIX_SPIN_LOCKS == 202405L && sysconf(_SC_SPIN_LOCKS) == 202405L);
    CHECK(_POSIX_TIMERS == 202405L && sysconf(_SC_TIMERS) == 202405L);
    CHECK(_POSIX_TIMEOUTS == 202405L && sysconf(_SC_TIMEOUTS) == 202405L);
    CHECK(_POSIX_ADVISORY_INFO == 202405L && sysconf(_SC_ADVISORY_INFO) == 202405L);
    CHECK(_POSIX_IPV6 == 202405L && sysconf(_SC_IPV6) == 202405L);
    CHECK(_POSIX_RAW_SOCKETS == 202405L && sysconf(_SC_RAW_SOCKETS) == 202405L);
    CHECK(_XOPEN_VERSION == 800 && sysconf(_SC_XOPEN_VERSION) == 800);
    CHECK(_XOPEN_UNIX == 1 && sysconf(_SC_XOPEN_UNIX) == 1);

    /* Explicitly unsupported optional groups return -1 without changing errno */
    int unsup[] = {
        _SC_PRIORITIZED_IO, _SC_TYPED_MEMORY_OBJECTS,
        _SC_THREAD_PRIO_INHERIT, _SC_THREAD_PRIO_PROTECT, _SC_THREAD_PROCESS_SHARED,
        _SC_XOPEN_CRYPT,
    };
    CHECK(_POSIX_PRIORITIZED_IO == -1 && _POSIX_TYPED_MEMORY_OBJECTS == -1);
    CHECK(_POSIX_THREAD_PRIO_INHERIT == -1 && _POSIX_THREAD_PRIO_PROTECT == -1);
    CHECK(_POSIX_THREAD_PROCESS_SHARED == -1 && _XOPEN_CRYPT == -1);
    for (size_t i = 0; i < sizeof unsup / sizeof unsup[0]; i++) {
        errno = EDOM;
        CHECK(sysconf(unsup[i]) == -1 && errno == EDOM);
    }
}

static void check_endian_cpio_tar_bits(void)
{
    CHECK(BYTE_ORDER == LITTLE_ENDIAN && LITTLE_ENDIAN != BIG_ENDIAN);
    CHECK(htobe16(0x1234) == 0x3412 && be16toh(0x3412) == 0x1234);
    CHECK(htobe32(0x12345678U) == 0x78563412U && be32toh(0x78563412U) == 0x12345678U);
    CHECK(htobe64(0x0102030405060708ULL) == 0x0807060504030201ULL);
    CHECK(be64toh(0x0807060504030201ULL) == 0x0102030405060708ULL);
    CHECK(htole16(0x1234) == 0x1234 && le16toh(0x1234) == 0x1234);
    CHECK(htole32(0x12345678U) == 0x12345678U && le32toh(0x12345678U) == 0x12345678U);
    CHECK(htole64(0x0102030405060708ULL) == 0x0102030405060708ULL);
    CHECK(le64toh(0x0102030405060708ULL) == 0x0102030405060708ULL);
    /* Addressable POSIX.1-2024 function symbols */
    uint16_t (*f16)(uint16_t) = (htobe16);
    uint32_t (*f32)(uint32_t) = (htobe32);
    uint64_t (*f64)(uint64_t) = (htobe64);
    uint16_t (*g16)(uint16_t) = (be16toh);
    uint32_t (*g32)(uint32_t) = (be32toh);
    uint64_t (*g64)(uint64_t) = (be64toh);
    uint16_t (*l16)(uint16_t) = (htole16);
    uint32_t (*l32)(uint32_t) = (htole32);
    uint64_t (*l64)(uint64_t) = (htole64);
    uint16_t (*r16)(uint16_t) = (le16toh);
    uint32_t (*r32)(uint32_t) = (le32toh);
    uint64_t (*r64)(uint64_t) = (le64toh);
    CHECK(f16(0xabcd) == 0xcdab && g16(0xcdab) == 0xabcd);
    CHECK(f32(0x11223344U) == 0x44332211U && g32(0x44332211U) == 0x11223344U);
    CHECK(f64(0x1122334455667788ULL) == 0x8877665544332211ULL);
    CHECK(g64(0x8877665544332211ULL) == 0x1122334455667788ULL);
    CHECK(l16(0x1234) == 0x1234 && r16(0x1234) == 0x1234);
    CHECK(l32(0x12345678U) == 0x12345678U && r32(0x12345678U) == 0x12345678U);
    CHECK(l64(0x123456789abcdef0ULL) == 0x123456789abcdef0ULL);
    CHECK(r64(0x123456789abcdef0ULL) == 0x123456789abcdef0ULL);

    CHECK(strcmp(MAGIC, "070707") == 0 && C_ISREG == 0100000 && C_ISDIR == 040000 && C_IRUSR == 0400);
    CHECK(strcmp(TMAGIC, "ustar") == 0 && TMAGLEN == 6 && strcmp(TVERSION, "00") == 0 && TVERSLEN == 2);
    CHECK(REGTYPE == '0' && DIRTYPE == '5' && SYMTYPE == '2' && TUREAD == 0400);

    char ssrc[] = "abcdefg", sdst[8];
    memset(sdst, 'Z', sizeof sdst);
    swab(ssrc, sdst, 7);
    CHECK(memcmp(sdst, "badcfeZZ", 8) == 0);
    swab(ssrc, sdst, -3);
    CHECK(memcmp(sdst, "badcfeZZ", 8) == 0);

    CHECK(ffsl(0L) == 0 && ffsl(1L) == 1 && ffsl(1L << 40) == 41 && ffsl((long)(1ULL << 63)) == 64);
    CHECK(ffsll(0LL) == 0 && ffsll(1LL << 32) == 33 && ffsll((long long)(1ULL << 63)) == 64);

    /* GNU strverscmp total order */
    const char *vseq[] = { "000", "00", "01", "010", "09", "0", "1", "9", "10", "a1", "a2", "a10" };
    for (size_t i = 0; i < sizeof vseq / sizeof vseq[0]; i++) {
        CHECK(strverscmp(vseq[i], vseq[i]) == 0);
        for (size_t j = i + 1; j < sizeof vseq / sizeof vseq[0]; j++) {
            CHECK(strverscmp(vseq[i], vseq[j]) < 0);
            CHECK(strverscmp(vseq[j], vseq[i]) > 0);
        }
    }

    /* BSD timeval helpers */
    struct timeval a = { 1, 700000 }, b = { 2, 500000 }, r;
    CHECK(timerisset(&a));
    timeradd(&a, &b, &r);
    CHECK(r.tv_sec == 4 && r.tv_usec == 200000);
    timersub(&r, &a, &r);
    CHECK(r.tv_sec == 2 && r.tv_usec == 500000 && timercmp(&r, &b, ==));
    CHECK(timercmp(&a, &b, <) && timercmp(&b, &a, >));
    timerclear(&r);
    CHECK(!timerisset(&r));
}

static volatile sig_atomic_t got_sig = 0;
static volatile int got_sigval = 0;
static volatile int got_sicode = 0;
static void sigq_handler(int sig, siginfo_t *si, void *uc)
{
    (void)uc;
    got_sig = sig;
    got_sigval = si->si_value.sival_int;
    got_sicode = si->si_code;
}

static void check_posix2024_io_and_signals(void)
{
    /* posix_close & posix_devctl */
    int p[2];
    CHECK(pipe(p) == 0);
    CHECK(write(p[1], "hello", 5) == 5);
    int avail = -1, info = -99;
    errno = EDOM;
    CHECK(posix_devctl(p[0], FIONREAD, &avail, sizeof avail, &info) == 0);
    CHECK(avail == 5 && info == 0 && errno == EDOM);
    CHECK(posix_devctl(-1, FIONREAD, &avail, sizeof avail, &info) == EBADF);
    CHECK(errno == EDOM);
    errno = 0;
    CHECK(posix_close(p[0], 99) == -1 && errno == EINVAL);
    CHECK(posix_close(p[0], POSIX_CLOSE_RESTART) == 0);
    CHECK(posix_close(p[1], 0) == 0);
    CHECK(posix_close(p[0], 0) == -1 && errno == EBADF);

    /* sigqueue */
    struct sigaction sa = { 0 }, old = { 0 };
    sa.sa_sigaction = sigq_handler;
    sa.sa_flags = SA_SIGINFO;
    CHECK(sigaction(SIGUSR1, &sa, &old) == 0);
    union sigval sv;
    sv.sival_int = 4242;
    CHECK(sigqueue(getpid(), SIGUSR1, sv) == 0);
    CHECK(got_sig == SIGUSR1 && got_sicode == SI_QUEUE && got_sigval == 4242);
    CHECK(sigaction(SIGUSR1, &old, NULL) == 0);

    /* sockatmark with TCP OOB */
    int srv = socket(AF_INET, SOCK_STREAM, 0);
    CHECK(srv >= 0);
    struct sockaddr_in addr = { 0 };
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    CHECK(bind(srv, (struct sockaddr *)&addr, sizeof addr) == 0);
    socklen_t alen = sizeof addr;
    CHECK(getsockname(srv, (struct sockaddr *)&addr, &alen) == 0);
    CHECK(listen(srv, 4) == 0);
    int cli = socket(AF_INET, SOCK_STREAM, 0);
    CHECK(cli >= 0 && connect(cli, (struct sockaddr *)&addr, sizeof addr) == 0);
    int acc = accept(srv, NULL, NULL);
    CHECK(acc >= 0);
    CHECK(sockatmark(acc) == 0);
    CHECK(send(cli, "X!", 2, MSG_OOB) == 2);
    CHECK(send(cli, "Y", 1, 0) == 1);
    char ch = 0;
    CHECK(recv(acc, &ch, 1, 0) == 1 && ch == 'X');
    CHECK(sockatmark(acc) == 1);
    CHECK(recv(acc, &ch, 1, MSG_OOB) == 1 && ch == '!');
    CHECK(recv(acc, &ch, 1, 0) == 1 && ch == 'Y');
    CHECK(sockatmark(acc) == 0);
    close(acc);
    close(cli);
    close(srv);
}

static void check_lfs64_mknod_prlimit(const char *dir)
{
    char p1[256], p2[256], f1[256], f2[256];
    snprintf(p1, sizeof p1, "%s/lfs.bin", dir);
    snprintf(p2, sizeof p2, "%s/lfs2.bin", dir);
    snprintf(f1, sizeof f1, "%s/fifo1", dir);
    snprintf(f2, sizeof f2, "%s/fifo2", dir);

    int fd = open64(p1, O_CREAT | O_RDWR | O_TRUNC, 0600);
    CHECK(fd >= 0);
    CHECK(posix_fallocate64(fd, 0, 4096) == 0);
    CHECK(posix_fadvise64(fd, 0, 4096, POSIX_FADV_NORMAL) == 0);
    CHECK(lockf64(fd, F_TLOCK, 4096) == 0);
    CHECK(lockf64(fd, F_ULOCK, 4096) == 0);
    CHECK(lseek64(fd, 16, SEEK_SET) == 16);
    CHECK(write(fd, "NPK64", 5) == 5);
    void *m = mmap64(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    CHECK(m != MAP_FAILED && memcmp((char *)m + 16, "NPK64", 5) == 0);
    CHECK(munmap(m, 4096) == 0);
    struct stat64 st;
    CHECK(fstat64(fd, &st) == 0 && st.st_size == 4096);
    CHECK(ftruncate64(fd, 128) == 0);
    CHECK(stat64(p1, &st) == 0 && st.st_size == 128);
    CHECK(lstat64(p1, &st) == 0 && S_ISREG(st.st_mode));
    CHECK(fstatat64(AT_FDCWD, p1, &st, 0) == 0 && st.st_size == 128);
    CHECK(truncate64(p1, 64) == 0 && stat64(p1, &st) == 0 && st.st_size == 64);
    close(fd);

    int fd2 = creat64(p2, 0600);
    CHECK(fd2 >= 0);
    close(fd2);
    int fd3 = openat64(AT_FDCWD, p2, O_RDONLY);
    CHECK(fd3 >= 0);
    close(fd3);

    /* stdio LFS64 */
    FILE *fp = fopen64(p1, "r+");
    CHECK(fp != NULL);
    CHECK(fseeko64(fp, 16, SEEK_SET) == 0 && ftello64(fp) == 16);
    fpos64_t pos;
    CHECK(fgetpos64(fp, &pos) == 0);
    char buf[8] = { 0 };
    CHECK(fread(buf, 1, 5, fp) == 5 && memcmp(buf, "NPK64", 5) == 0);
    CHECK(fsetpos64(fp, &pos) == 0 && ftello64(fp) == 16);
    fp = freopen64(p1, "r", fp);
    CHECK(fp != NULL && fclose(fp) == 0);
    FILE *tf = tmpfile64();
    CHECK(tf != NULL && fputs("tmp64", tf) >= 0 && fclose(tf) == 0);

    /* statvfs64, rlimit64, prlimit/prlimit64 */
    struct statvfs64 svfs;
    CHECK(statvfs64(dir, &svfs) == 0 && svfs.f_bsize > 0);
    int dfd = open(dir, O_RDONLY | O_DIRECTORY);
    CHECK(dfd >= 0 && fstatvfs64(dfd, &svfs) == 0 && svfs.f_namemax > 0);

    struct rlimit rl;
    struct rlimit64 rl64;
    CHECK(getrlimit64(RLIMIT_NOFILE, &rl64) == 0 && rl64.rlim_cur > 0);
    CHECK(setrlimit64(RLIMIT_NOFILE, &rl64) == 0);
    CHECK(prlimit(0, RLIMIT_NOFILE, NULL, &rl) == 0 && rl.rlim_cur == rl64.rlim_cur);
    CHECK(prlimit64(0, RLIMIT_NOFILE, NULL, &rl64) == 0 && rl.rlim_max == rl64.rlim_max);

    /* mknod / mknodat creating FIFOs */
    CHECK(mknod(f1, S_IFIFO | 0600, 0) == 0);
    CHECK(stat64(f1, &st) == 0 && S_ISFIFO(st.st_mode));
    CHECK(mknodat(dfd, "fifo2", S_IFIFO | 0600, 0) == 0);
    CHECK(stat64(f2, &st) == 0 && S_ISFIFO(st.st_mode));
    close(dfd);

    /* dirent64, scandir64, alphasort64, versionsort/versionsort64 */
    char vdir[256];
    snprintf(vdir, sizeof vdir, "%s/vdir", dir);
    CHECK(mkdir(vdir, 0700) == 0);
    const char *names[] = { "v10", "v2", "v1" };
    for (int i = 0; i < 3; i++) {
        char fp_path[300];
        snprintf(fp_path, sizeof fp_path, "%s/%s", vdir, names[i]);
        int f = creat64(fp_path, 0600);
        CHECK(f >= 0);
        close(f);
    }
    DIR *dp = opendir(vdir);
    CHECK(dp != NULL);
    int seen = 0;
    struct dirent64 *de;
    while ((de = readdir64(dp)) != NULL) {
        if (de->d_name[0] == 'v') seen++;
    }
    CHECK(seen == 3 && closedir(dp) == 0);
    struct dirent **list = NULL;
    int n = scandir(vdir, &list, NULL, versionsort);
    CHECK(n == 5);
    int vi = 0;
    const char *want[] = { "v1", "v2", "v10" };
    for (int i = 0; i < n; i++) {
        if (list[i]->d_name[0] == 'v') { CHECK(strcmp(list[i]->d_name, want[vi++]) == 0); }
        free(list[i]);
    }
    free(list);
    CHECK(vi == 3);
    struct dirent64 **list64 = NULL;
    int n64 = scandir64(vdir, &list64, NULL, versionsort64);
    CHECK(n64 == 5);
    for (int i = 0; i < n64; i++) free(list64[i]);
    free(list64);
    n64 = scandir64(vdir, &list64, NULL, alphasort64);
    CHECK(n64 == 5);
    for (int i = 0; i < n64; i++) free(list64[i]);
    free(list64);
}

static void check_spawn_chdir(const char *dir)
{
    char sub[256];
    snprintf(sub, sizeof sub, "%s/spawn_sub", dir);
    CHECK(mkdir(sub, 0700) == 0);
    char expected[256];
    CHECK(realpath(sub, expected) != NULL);

    for (int mode = 0; mode < 4; mode++) {
        int p[2];
        CHECK(pipe(p) == 0);
        posix_spawn_file_actions_t fa;
        CHECK(posix_spawn_file_actions_init(&fa) == 0);
        CHECK(posix_spawn_file_actions_addchdir(&fa, NULL) == EINVAL);
        CHECK(posix_spawn_file_actions_addfchdir(&fa, -1) == EBADF);
        int dfd = -1;
        if (mode == 0) {
            CHECK(posix_spawn_file_actions_addchdir(&fa, sub) == 0);
        } else if (mode == 1) {
            dfd = open(sub, O_RDONLY | O_DIRECTORY);
            CHECK(dfd >= 0 && posix_spawn_file_actions_addfchdir(&fa, dfd) == 0);
        } else if (mode == 2) {
            CHECK(posix_spawn_file_actions_addchdir_np(&fa, sub) == 0);
        } else {
            dfd = open(sub, O_RDONLY | O_DIRECTORY);
            CHECK(dfd >= 0 && posix_spawn_file_actions_addfchdir_np(&fa, dfd) == 0);
        }
        CHECK(posix_spawn_file_actions_adddup2(&fa, p[1], 1) == 0);
        CHECK(posix_spawn_file_actions_addclose(&fa, p[0]) == 0);
        CHECK(posix_spawn_file_actions_addclose(&fa, p[1]) == 0);
        char *argv[] = { "pwd", NULL };
        pid_t child = 0;
        CHECK(posix_spawnp(&child, "pwd", &fa, NULL, argv, environ) == 0);
        close(p[1]);
        if (dfd >= 0) close(dfd);
        char out[256] = { 0 };
        ssize_t got = read(p[0], out, sizeof out - 1);
        close(p[0]);
        int status = 0;
        CHECK(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0);
        CHECK(got > 0);
        while (got > 0 && (out[got - 1] == '\n' || out[got - 1] == '\r')) out[--got] = '\0';
        CHECK(strcmp(out, expected) == 0);
        CHECK(posix_spawn_file_actions_destroy(&fa) == 0);
    }
}

/* Synthetic virtual filesystem for GLOB_ALTDIRFUNC */
struct alt_state {
    int idx;
};
static int alt_opens, alt_reads, alt_closes, alt_stats, alt_lstats;
static struct dirent alt_ents[3];

static void *alt_opendir(const char *path)
{
    alt_opens++;
    if (strcmp(path, "/vroot") != 0 && strcmp(path, "/vroot/") != 0) { errno = ENOENT; return NULL; }
    struct alt_state *st = calloc(1, sizeof *st);
    return st;
}
static void *alt_readdir(void *d)
{
    alt_reads++;
    struct alt_state *st = d;
    if (st->idx >= 3) return NULL;
    return &alt_ents[st->idx++];
}
static void alt_closedir(void *d)
{
    alt_closes++;
    free(d);
}
static int alt_stat(const char *path, struct stat *st)
{
    alt_stats++;
    memset(st, 0, sizeof *st);
    if (strcmp(path, "/vroot") == 0 || strcmp(path, "/vroot/") == 0 || strstr(path, "dir")) st->st_mode = S_IFDIR | 0755;
    else st->st_mode = S_IFREG | 0644;
    return 0;
}
static int alt_lstat(const char *path, struct stat *st)
{
    alt_lstats++;
    return alt_stat(path, st);
}

static void check_optreset_and_glob(const char *dir)
{
    /* BSD optreset */
    char *av1[] = { "prog", "-ab", "x", NULL };
    optind = 1; opterr = 0; optreset = 1;
    CHECK(getopt(3, av1, "ab") == 'a');
    /* Reset mid-cluster with optreset */
    char *av2[] = { "prog", "-c", "val", NULL };
    optreset = 1;
    CHECK(getopt(3, av2, "c:") == 'c' && strcmp(optarg, "val") == 0);
    CHECK(getopt(3, av2, "c:") == -1);
    /* optreset with getopt_long */
    struct option opts[] = { { "alpha", required_argument, NULL, 'A' }, { 0, 0, 0, 0 } };
    char *av3[] = { "prog", "--alpha=ok", NULL };
    optreset = 1;
    CHECK(getopt_long(2, av3, "", opts, NULL) == 'A' && strcmp(optarg, "ok") == 0);

    /* GLOB_NOMAGIC, GLOB_PERIOD, GLOB_ONLYDIR, GLOB_TILDE, GLOB_TILDE_CHECK, glob64 */
    char gdir[256];
    snprintf(gdir, sizeof gdir, "%s/gdir", dir);
    CHECK(mkdir(gdir, 0700) == 0);
    char sub[300], hid[300], reg[300];
    snprintf(sub, sizeof sub, "%s/sub", gdir);
    snprintf(hid, sizeof hid, "%s/.hidden", gdir);
    snprintf(reg, sizeof reg, "%s/plain.txt", gdir);
    CHECK(mkdir(sub, 0700) == 0);
    int f = creat(hid, 0600); CHECK(f >= 0); close(f);
    f = creat(reg, 0600); CHECK(f >= 0); close(f);

    glob64_t g64 = { 0 };
    CHECK(glob64("no_such_literal_804", GLOB_NOMAGIC, NULL, &g64) == 0);
    CHECK(g64.gl_pathc == 1 && strcmp(g64.gl_pathv[0], "no_such_literal_804") == 0);
    CHECK((g64.gl_flags & (GLOB_NOMAGIC | GLOB_NOCHECK)) == (GLOB_NOMAGIC | GLOB_NOCHECK));
    globfree64(&g64);

    g64 = (glob64_t){ 0 };
    CHECK(glob64("no_such_wild_804_*", GLOB_NOMAGIC, NULL, &g64) == GLOB_NOMATCH);

    char pat[300];
    snprintf(pat, sizeof pat, "%s/*", gdir);
    glob_t g = { 0 };
    CHECK(glob(pat, GLOB_PERIOD, NULL, &g) == 0);
    int found_hidden = 0;
    for (size_t i = 0; i < g.gl_pathc; i++) {
        if (strstr(g.gl_pathv[i], "/.hidden")) found_hidden = 1;
    }
    CHECK(found_hidden && (g.gl_flags & GLOB_MAGCHAR));
    globfree(&g);

    g = (glob_t){ 0 };
    CHECK(glob(pat, GLOB_ONLYDIR | GLOB_MARK, NULL, &g) == 0);
    CHECK(g.gl_pathc == 1 && strstr(g.gl_pathv[0], "/sub/") != NULL);
    globfree(&g);

    /* GLOB_TILDE and GLOB_TILDE_CHECK */
    CHECK(setenv("HOME", gdir, 1) == 0);
    g = (glob_t){ 0 };
    CHECK(glob("~/plain.txt", GLOB_TILDE, NULL, &g) == 0);
    CHECK(g.gl_pathc == 1 && strcmp(g.gl_pathv[0], reg) == 0);
    globfree(&g);
    g = (glob_t){ 0 };
    CHECK(glob("~no_such_user_804_xyz/foo", GLOB_TILDE_CHECK, NULL, &g) == GLOB_NOMATCH);

    /* GLOB_ALTDIRFUNC */
    memset(alt_ents, 0, sizeof alt_ents);
    strcpy(alt_ents[0].d_name, "beta.c");
    strcpy(alt_ents[1].d_name, "alpha.c");
    strcpy(alt_ents[2].d_name, "adir");
    alt_opens = alt_reads = alt_closes = alt_stats = alt_lstats = 0;
    g = (glob_t){ 0 };
    g.gl_opendir = alt_opendir;
    g.gl_readdir = alt_readdir;
    g.gl_closedir = alt_closedir;
    g.gl_stat = alt_stat;
    g.gl_lstat = alt_lstat;
    CHECK(glob("/vroot/*", GLOB_ALTDIRFUNC | GLOB_MARK, NULL, &g) == 0);
    CHECK(alt_opens == 1 && alt_closes == 1 && alt_reads == 4 && alt_stats == 4);
    CHECK(g.gl_pathc == 3);
    CHECK(strcmp(g.gl_pathv[0], "/vroot/adir/") == 0);
    CHECK(strcmp(g.gl_pathv[1], "/vroot/alpha.c") == 0);
    CHECK(strcmp(g.gl_pathv[2], "/vroot/beta.c") == 0);
    globfree(&g);
}

static void check_net_if_and_dbs(void)
{
    unsigned idx = if_nametoindex("lo");
    CHECK(idx > 0);
    char ifname[IF_NAMESIZE] = { 0 };
    CHECK(if_indextoname(idx, ifname) == ifname && strcmp(ifname, "lo") == 0);
    CHECK(if_nametoindex("no_such_if_804") == 0);
    errno = 0;
    CHECK(if_indextoname(999999U, ifname) == NULL && errno == ENXIO);
    struct if_nameindex *ifs = if_nameindex();
    CHECK(ifs != NULL);
    int found_lo = 0;
    for (size_t i = 0; ifs[i].if_index != 0 && ifs[i].if_name != NULL; i++) {
        if (ifs[i].if_index == idx && strcmp(ifs[i].if_name, "lo") == 0) found_lo = 1;
    }
    CHECK(found_lo);
    if_freenameindex(ifs);

    /* Protocol DB */
    struct protoent *pe = getprotobyname("tcp");
    CHECK(pe != NULL && pe->p_proto == 6 && strcasecmp(pe->p_name, "tcp") == 0);
    pe = getprotobynumber(17);
    CHECK(pe != NULL && pe->p_proto == 17 && strcasecmp(pe->p_name, "udp") == 0);
    CHECK(getprotobyname("no_such_proto_804") == NULL);
    setprotoent(0);
    int pcount = 0;
    while ((pe = getprotoent()) != NULL) {
        CHECK(pe->p_name != NULL && pe->p_proto >= 0);
        pcount++;
    }
    endprotoent();
    if (access("/etc/protocols", R_OK) == 0) CHECK(pcount > 0);

    /* Network DB */
    setnetent(0);
    struct netent *first_net = getnetent();
    if (first_net != NULL) {
        char saved_name[128];
        strncpy(saved_name, first_net->n_name, sizeof saved_name - 1);
        saved_name[sizeof saved_name - 1] = '\0';
        uint32_t saved_net = first_net->n_net;
        endnetent();
        struct netent *by_n = getnetbyname(saved_name);
        CHECK(by_n != NULL && by_n->n_net == saved_net);
        struct netent *by_a = getnetbyaddr(saved_net, AF_INET);
        CHECK(by_a != NULL && by_a->n_net == saved_net);
    } else {
        endnetent();
    }
    CHECK(getnetbyname("no_such_net_804") == NULL);
}

/* XSI <search.h> */
static int cmp_int(const void *a, const void *b)
{
    int ia = *(const int *)a, ib = *(const int *)b;
    return (ia > ib) - (ia < ib);
}
static int walk_vals[128];
static int walk_count;
static void tree_visitor(const void *nodep, VISIT which, int depth)
{
    (void)depth;
    if (which == postorder || which == leaf) {
        const int *v = *(const int *const *)nodep;
        if (walk_count < 128) walk_vals[walk_count++] = *v;
    }
}
static int destroyed_count;
static void free_dummy(void *p) { (void)p; destroyed_count++; }

static void check_search(void)
{
    /* insque / remque */
    struct qnode { struct qnode *next, *prev; int val; } q[3] = {
        { NULL, NULL, 10 }, { NULL, NULL, 20 }, { NULL, NULL, 30 }
    };
    insque(&q[0], NULL);
    insque(&q[1], &q[0]);
    insque(&q[2], &q[0]); /* order: q0 -> q2 -> q1 */
    CHECK(q[0].next == &q[2] && q[2].prev == &q[0] && q[2].next == &q[1] && q[1].prev == &q[2]);
    remque(&q[2]);
    CHECK(q[0].next == &q[1] && q[1].prev == &q[0]);

    /* lfind / lsearch */
    int arr[16] = { 5, 10, 15 };
    size_t nel = 3;
    int k10 = 10, k20 = 20;
    CHECK(lfind(&k20, arr, &nel, sizeof(int), cmp_int) == NULL && nel == 3);
    CHECK(*(int *)lfind(&k10, arr, &nel, sizeof(int), cmp_int) == 10);
    int *ins = lsearch(&k20, arr, &nel, sizeof(int), cmp_int);
    CHECK(ins == &arr[3] && *ins == 20 && nel == 4);
    CHECK(lsearch(&k10, arr, &nel, sizeof(int), cmp_int) == &arr[1] && nel == 4);

    /* hcreate / hsearch / hdestroy */
    CHECK(hcreate(256) != 0);
    static char hkeys[200][16];
    for (int i = 0; i < 200; i++) {
        snprintf(hkeys[i], sizeof hkeys[i], "key_%03d", i);
        ENTRY e = { hkeys[i], (void *)(intptr_t)(i + 1) };
        ENTRY *r = hsearch(e, ENTER);
        CHECK(r != NULL && r->key == hkeys[i] && r->data == e.data);
    }
    for (int i = 0; i < 200; i++) {
        ENTRY q_e = { hkeys[i], NULL };
        ENTRY *r = hsearch(q_e, FIND);
        CHECK(r != NULL && r->data == (void *)(intptr_t)(i + 1));
    }
    ENTRY miss = { "absent_key", NULL };
    CHECK(hsearch(miss, FIND) == NULL);
    hdestroy();

    /* tsearch / tfind / tdelete / twalk / tdestroy */
    void *root = NULL;
    int vals[64];
    for (int i = 0; i < 64; i++) vals[i] = i;
    /* Insert in scrambled order + sorted suffix to trigger AVL rotations */
    for (int i = 0; i < 64; i++) {
        int idx = (i * 29 + 7) & 63;
        void **node = tsearch(&vals[idx], &root, cmp_int);
        CHECK(node != NULL && *node == &vals[idx]);
    }
    for (int i = 0; i < 64; i++) {
        void **node = tfind(&vals[i], &root, cmp_int);
        CHECK(node != NULL && *node == &vals[i]);
    }
    walk_count = 0;
    twalk(root, tree_visitor);
    CHECK(walk_count == 64);
    for (int i = 0; i < 64; i++) CHECK(walk_vals[i] == i);

    /* Delete all even values, verify odd values stay sorted */
    for (int i = 0; i < 64; i += 2) {
        CHECK(tdelete(&vals[i], &root, cmp_int) != NULL);
        CHECK(tfind(&vals[i], &root, cmp_int) == NULL);
    }
    walk_count = 0;
    twalk(root, tree_visitor);
    CHECK(walk_count == 32);
    for (int i = 0; i < 32; i++) CHECK(walk_vals[i] == i * 2 + 1);

    destroyed_count = 0;
    tdestroy(root, free_dummy);
    CHECK(destroyed_count == 32);

    /* Deleting sole root returns non-NULL and clears root */
    root = NULL;
    CHECK(tsearch(&vals[0], &root, cmp_int) != NULL);
    CHECK(tdelete(&vals[0], &root, cmp_int) != NULL && root == NULL);
}

static void check_sysv_ipc(const char *dir)
{
    char kfile[256];
    snprintf(kfile, sizeof kfile, "%s/ftok.key", dir);
    int fd = creat(kfile, 0600);
    CHECK(fd >= 0);
    close(fd);
    key_t k1 = ftok(kfile, 'A'), k2 = ftok(kfile, 'A'), k3 = ftok(kfile, 'B');
    CHECK(k1 != (key_t)-1 && k1 == k2 && k1 != k3);
    CHECK(ftok("/no/such/ftok/path/804", 'A') == (key_t)-1 && errno == ENOENT);

    /* Message queue */
    int qid = msgget(IPC_PRIVATE, IPC_CREAT | IPC_EXCL | 0600);
    CHECK(qid >= 0);
    struct { long mtype; char mtext[16]; } s1 = { 2, "second" }, s2 = { 1, "first" }, r = { 0 };
    CHECK(msgsnd(qid, &s1, 7, 0) == 0 && msgsnd(qid, &s2, 6, 0) == 0);
    struct msqid_ds mds;
    CHECK(msgctl(qid, IPC_STAT, &mds) == 0 && mds.msg_qnum == 2);
    CHECK(msgrcv(qid, &r, sizeof r.mtext, 1, 0) == 6 && strcmp(r.mtext, "first") == 0);
    CHECK(msgrcv(qid, &r, sizeof r.mtext, 2, 0) == 7 && strcmp(r.mtext, "second") == 0);
    CHECK(msgctl(qid, IPC_RMID, NULL) == 0);

    /* Semaphore set */
    int sid = semget(IPC_PRIVATE, 2, IPC_CREAT | IPC_EXCL | 0600);
    CHECK(sid >= 0);
    CHECK(semctl(sid, 0, SETVAL, 1) == 0 && semctl(sid, 0, GETVAL) == 1);
    struct semid_ds sds;
    CHECK(semctl(sid, 0, IPC_STAT, &sds) == 0 && sds.sem_nsems == 2);
    struct sembuf dec = { 0, -1, 0 };
    CHECK(semop(sid, &dec, 1) == 0 && semctl(sid, 0, GETVAL) == 0);
    struct timespec short_to = { 0, 5000000 }; /* 5 ms */
    errno = 0;
    CHECK(semtimedop(sid, &dec, 1, &short_to) == -1 && errno == EAGAIN);
    CHECK(semctl(sid, 0, IPC_RMID) == 0);

    /* Shared memory with cross-process handoff */
    int shmid = shmget(IPC_PRIVATE, 4096, IPC_CREAT | IPC_EXCL | 0600);
    CHECK(shmid >= 0);
    char *seg = shmat(shmid, NULL, 0);
    CHECK(seg != (void *)-1);
    strcpy(seg, "parent");
    pid_t child = fork();
    CHECK(child >= 0);
    if (child == 0) {
        if (strcmp(seg, "parent") != 0) _exit(10);
        strcpy(seg, "child_ok");
        _exit(0);
    }
    int status = 0;
    CHECK(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    CHECK(strcmp(seg, "child_ok") == 0);
    struct shmid_ds shds;
    CHECK(shmctl(shmid, IPC_STAT, &shds) == 0 && shds.shm_segsz == 4096);
    CHECK(shmdt(seg) == 0);
    CHECK(shmctl(shmid, IPC_RMID, NULL) == 0);
}

static void call_vsyslog(int pri, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsyslog(pri, fmt, ap);
    va_end(ap);
}

static void write_u32_le(unsigned char *p, uint32_t v)
{
    p[0] = (unsigned char)(v & 0xff);
    p[1] = (unsigned char)((v >> 8) & 0xff);
    p[2] = (unsigned char)((v >> 16) & 0xff);
    p[3] = (unsigned char)((v >> 24) & 0xff);
}
static void write_u32_be(unsigned char *p, uint32_t v)
{
    p[0] = (unsigned char)((v >> 24) & 0xff);
    p[1] = (unsigned char)((v >> 16) & 0xff);
    p[2] = (unsigned char)((v >> 8) & 0xff);
    p[3] = (unsigned char)(v & 0xff);
}

static void build_mo_file(const char *path)
{
    /* Sorted original strings: "cat\0cats" (len 8), "hello" (len 5) */
    const char *o0 = "cat\0cats"; uint32_t o0_len = 8;
    const char *o1 = "hello";    uint32_t o1_len = 5;
    const char *t0 = "chat\0chats"; uint32_t t0_len = 10;
    const char *t1 = "bonjour";    uint32_t t1_len = 7;
    unsigned char buf[256] = { 0 };
    uint32_t orig_tab = 28;
    uint32_t tran_tab = 28 + 16;
    uint32_t str_off = 28 + 32;
    write_u32_le(buf + 0, 0x950412deU);
    write_u32_le(buf + 4, 0);
    write_u32_le(buf + 8, 2);
    write_u32_le(buf + 12, orig_tab);
    write_u32_le(buf + 16, tran_tab);
    write_u32_le(buf + 20, 0);
    write_u32_le(buf + 24, 0);
    uint32_t p = str_off;
    write_u32_le(buf + orig_tab + 0, o0_len); write_u32_le(buf + orig_tab + 4, p);
    memcpy(buf + p, o0, o0_len + 1); p += o0_len + 1;
    write_u32_le(buf + orig_tab + 8, o1_len); write_u32_le(buf + orig_tab + 12, p);
    memcpy(buf + p, o1, o1_len + 1); p += o1_len + 1;
    write_u32_le(buf + tran_tab + 0, t0_len); write_u32_le(buf + tran_tab + 4, p);
    memcpy(buf + p, t0, t0_len + 1); p += t0_len + 1;
    write_u32_le(buf + tran_tab + 8, t1_len); write_u32_le(buf + tran_tab + 12, p);
    memcpy(buf + p, t1, t1_len + 1); p += t1_len + 1;
    int fd = open(path, O_CREAT | O_WRONLY | O_TRUNC, 0600);
    CHECK(fd >= 0 && write(fd, buf, p) == (ssize_t)p && close(fd) == 0);
}

static void build_cat_file(const char *path)
{
    /* Big-endian 0xFF88FF89 X/Open .cat with set 1, msg 2 -> "catalog_ok" */
    unsigned char buf[128] = { 0 };
    const char *msg = "catalog_ok";
    uint32_t mlen = (uint32_t)strlen(msg);
    write_u32_be(buf + 0, 0xff88ff89U);
    write_u32_be(buf + 4, 1);  /* nsets */
    write_u32_be(buf + 8, 1);  /* total msgs */
    write_u32_be(buf + 12, 12); /* set table size */
    write_u32_be(buf + 16, 24); /* offset from byte 20 to text */
    /* set entry at 20: set_id=1, nmsgs=1, first_msg_idx=0 */
    write_u32_be(buf + 20, 1);
    write_u32_be(buf + 24, 1);
    write_u32_be(buf + 28, 0);
    /* msg entry at 32: msg_id=2, len=mlen, text_off=0 */
    write_u32_be(buf + 32, 2);
    write_u32_be(buf + 36, mlen);
    write_u32_be(buf + 40, 0);
    memcpy(buf + 44, msg, mlen + 1);
    uint32_t total = 44 + mlen + 1;
    int fd = open(path, O_CREAT | O_WRONLY | O_TRUNC, 0600);
    CHECK(fd >= 0 && write(fd, buf, total) == (ssize_t)total && close(fd) == 0);
}

static void check_syslog_fmtmsg_monetary_intl_utmpx(const char *dir)
{
    /* Capture stderr in a pipe to check syslog(LOG_PERROR) and fmtmsg(MM_PRINT) */
    int p[2];
    CHECK(pipe(p) == 0);
    int saved_err = dup(2);
    CHECK(saved_err >= 0 && dup2(p[1], 2) == 2);

    openlog("npk804", LOG_PID | LOG_PERROR, LOG_USER);
    int prev_mask = setlogmask(LOG_UPTO(LOG_WARNING));
    CHECK(prev_mask == LOG_UPTO(LOG_DEBUG));
    syslog(LOG_INFO, "suppressed_info");
    errno = ENOENT;
    syslog(LOG_ERR, "boom=%d %m", 7);
    call_vsyslog(LOG_WARNING, "warn=%s", "ok");
    closelog();
    setlogmask(LOG_UPTO(LOG_DEBUG));

    CHECK(unsetenv("MSGVERB") == 0);
    CHECK(fmtmsg(MM_PRINT, "NPK:test", MM_ERROR, "bad input", "retry now", "NPK:001") == MM_OK);
    CHECK(setenv("MSGVERB", "label:text", 1) == 0);
    CHECK(fmtmsg(MM_PRINT, "NPK:short", MM_WARNING, "only text", "ignored", "NPK:002") == MM_OK);
    CHECK(unsetenv("MSGVERB") == 0);
    CHECK(fmtmsg(MM_PRINT, "badlabel_no_colon", MM_ERROR, "x", NULL, NULL) == MM_NOTOK);
    CHECK(fmtmsg(MM_PRINT, "NPK:x", 99, "x", NULL, NULL) == MM_NOTOK);

    CHECK(dup2(saved_err, 2) == 2);
    close(saved_err);
    close(p[1]);
    char cap[1024] = { 0 };
    ssize_t n = read(p[0], cap, sizeof cap - 1);
    close(p[0]);
    CHECK(n > 0);
    CHECK(strstr(cap, "suppressed_info") == NULL);
    CHECK(strstr(cap, "npk804[") != NULL && strstr(cap, "boom=7 No such file or directory") != NULL);
    CHECK(strstr(cap, "warn=ok") != NULL);
    CHECK(strstr(cap, "NPK:test: ERROR: bad input\nTO FIX: retry now  NPK:001\n") != NULL);
    CHECK(strstr(cap, "NPK:short: only text\n") != NULL && strstr(cap, "ignored") == NULL);

    /* Monetary formatting: strfmon & strfmon_l */
    char mbuf[128];
    CHECK(setlocale(LC_ALL, "C") != NULL);
    ssize_t r1 = strfmon(mbuf, sizeof mbuf, "[%n|%i|%(n|%!n]", 1234.56, 1234.56, -42.5, 9.5);
    CHECK(r1 == 30 && strcmp(mbuf, "[1234.56|1234.56|(42.50)|9.50]") == 0);
    locale_t us = newlocale(LC_ALL_MASK, "en_US.UTF-8", (locale_t)0);
    CHECK(us != (locale_t)0);
    ssize_t r2 = strfmon_l(mbuf, sizeof mbuf, us, "[%n|%i|%(n|%!n|%#5n|%^n]",
                           1234.56, 1234.56, -42.5, 9.5, 12.3, 1234.56);
    CHECK(r2 == 59 && strcmp(mbuf, "[$1,234.56|USD 1,234.56|($42.50)|9.50| $    12.30|$1234.56]") == 0);
    errno = 0;
    CHECK(strfmon_l(mbuf, 4, us, "%n", 1234.56) == -1 && errno == E2BIG);
    freelocale(us);

    /* POSIX.1-2024 <libintl.h> with a real GNU .mo catalog */
    char locroot[256], ldir1[300], ldir2[320], mo_path[350];
    snprintf(locroot, sizeof locroot, "%s/locale", dir);
    snprintf(ldir1, sizeof ldir1, "%s/fr_FR", locroot);
    snprintf(ldir2, sizeof ldir2, "%s/LC_MESSAGES", ldir1);
    snprintf(mo_path, sizeof mo_path, "%s/npkdemo.mo", ldir2);
    CHECK(mkdir(locroot, 0700) == 0 && mkdir(ldir1, 0700) == 0 && mkdir(ldir2, 0700) == 0);
    build_mo_file(mo_path);

    CHECK(strcmp(textdomain(NULL), "messages") == 0);
    CHECK(strcmp(bindtextdomain("npkdemo", locroot), locroot) == 0);
    CHECK(strcmp(bindtextdomain("npkdemo", NULL), locroot) == 0);
    CHECK(strcmp(bind_textdomain_codeset("npkdemo", "UTF-8"), "UTF-8") == 0);
    CHECK(strcmp(textdomain("npkdemo"), "npkdemo") == 0);
    CHECK(setlocale(LC_MESSAGES, "fr_FR.UTF-8") != NULL);
    CHECK(strcmp(gettext("hello"), "bonjour") == 0);
    CHECK(strcmp(dgettext("npkdemo", "hello"), "bonjour") == 0);
    CHECK(strcmp(dcgettext("npkdemo", "hello", LC_MESSAGES), "bonjour") == 0);
    CHECK(strcmp(ngettext("cat", "cats", 1), "chat") == 0);
    CHECK(strcmp(dngettext("npkdemo", "cat", "cats", 3), "chats") == 0);
    CHECK(strcmp(dcngettext("npkdemo", "cat", "cats", 0, LC_MESSAGES), "chats") == 0);
    CHECK(strcmp(gettext("untranslated"), "untranslated") == 0);
    CHECK(setlocale(LC_MESSAGES, "C") != NULL);
    CHECK(strcmp(gettext("hello"), "hello") == 0);
    CHECK(strcmp(ngettext("cat", "cats", 2), "cats") == 0);
    CHECK(strcmp(textdomain(""), "messages") == 0);

    /* POSIX <nl_types.h> */
    char cat_path[300];
    snprintf(cat_path, sizeof cat_path, "%s/demo.cat", dir);
    build_cat_file(cat_path);
    nl_catd cat = catopen(cat_path, NL_CAT_LOCALE);
    CHECK(cat != (nl_catd)-1);
    CHECK(strcmp(catgets(cat, 1, 2, "fallback"), "catalog_ok") == 0);
    CHECK(strcmp(catgets(cat, 1, 99, "fallback"), "fallback") == 0);
    CHECK(catclose(cat) == 0);
    CHECK(catopen("/no/such/catalog/804.cat", 0) == (nl_catd)-1);
    CHECK(strcmp(catgets((nl_catd)-1, 1, 1, "def"), "def") == 0);
    CHECK(catclose((nl_catd)-1) == -1 && errno == EBADF);

    /* XSI <utmpx.h> empty accounting database */
    struct utmpx u = { 0 };
    setutxent();
    CHECK(getutxent() == NULL);
    CHECK(getutxid(&u) == NULL);
    CHECK(getutxline(&u) == NULL);
    CHECK(pututxline(&u) == NULL);
    endutxent();

    /* dladdr / dlinfo behavior in static vs shared builds */
    Dl_info di = { 0 };
    int dr = dladdr((void *)&check_option_groups, &di);
    (void)dr;
    CHECK(dladdr((void *)0x1, &di) == 0);
    long lmid = -1;
    int ir = dlinfo((void *)0xdeadbeefUL, RTLD_DI_LMID, &lmid);
    CHECK(ir == -1 && dlerror() != NULL && dlerror() == NULL);
}

int main(void)
{
    char tmpl[] = "/tmp/npk804-XXXXXX";
    const char *tbase = getenv("TMPDIR");
    char dir[256];
    if (tbase && tbase[0]) {
        snprintf(dir, sizeof dir, "%s/npk804-XXXXXX", tbase);
    } else {
        strcpy(dir, tmpl);
    }
    CHECK(mkdtemp(dir) != NULL);

    check_option_groups();
    check_endian_cpio_tar_bits();
    check_posix2024_io_and_signals();
    check_lfs64_mknod_prlimit(dir);
    check_spawn_chdir(dir);
    check_optreset_and_glob(dir);
    check_net_if_and_dbs();
    check_search();
    check_sysv_ipc(dir);
    check_syslog_fmtmsg_monetary_intl_utmpx(dir);

    puts("posix options ok");
    return 0;
}
