#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <ftw.h>
#include <getopt.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <unistd.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "fail %s:%d (errno=%d)\n", __FILE__, __LINE__, errno); return 1; } } while (0)

static int no_dots(const struct dirent *e) {
    return e->d_name[0] != '.';
}

struct walk_rec {
    char items[32][64];
    int types[32];
    int bases[32];
    int levels[32];
    int count;
    int stop_at;
    int check_chdir;
};

static struct walk_rec gwalk;

static int cmp_rec(const void *a, const void *b) {
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

static int record_nftw(const char *path, const struct stat *sb, int type, struct FTW *fb) {
    (void)sb;
    if (gwalk.check_chdir && type == FTW_F) {
        /* With FTW_CHDIR, basename must be directly stat-able in CWD */
        struct stat local;
        if (stat(path + fb->base, &local) != 0) return 99;
    }
    if (gwalk.count < 32) {
        snprintf(gwalk.items[gwalk.count], 64, "%s", path);
        gwalk.types[gwalk.count] = type;
        gwalk.bases[gwalk.count] = fb->base;
        gwalk.levels[gwalk.count] = fb->level;
        gwalk.count++;
    }
    if (gwalk.stop_at > 0 && gwalk.count >= gwalk.stop_at) return 77;
    return 0;
}

static int record_ftw(const char *path, const struct stat *sb, int type) {
    (void)sb;
    if (gwalk.count < 32) {
        snprintf(gwalk.items[gwalk.count], 64, "%s", path);
        gwalk.types[gwalk.count] = type;
        gwalk.count++;
    }
    return 0;
}

static const char *type_tag(int t) {
    if (t == FTW_F) return "F";
    if (t == FTW_D) return "D";
    if (t == FTW_DNR) return "DNR";
    if (t == FTW_NS) return "NS";
    if (t == FTW_SL) return "SL";
    if (t == FTW_DP) return "DP";
    if (t == FTW_SLN) return "SLN";
    return "?";
}

struct lock_ctx {
    int fd;
    int ready_fd;
};

static void *lock_waiter(void *arg) {
    struct lock_ctx *c = arg;
    char b = 'L';
    if (write(c->ready_fd, &b, 1) != 1) return NULL;
    lockf(c->fd, F_LOCK, 16);
    return (void *)1;
}

int main(void) {
    /* flock + lockf across processes + deferred cancellation on F_LOCK */
    int fd = open("lockfile", O_CREAT | O_RDWR | O_TRUNC, 0600);
    CHECK(fd >= 0);
    CHECK(write(fd, "0123456789abcdef", 16) == 16);
    CHECK(flock(fd, LOCK_EX) == 0);
    pid_t pid = fork();
    CHECK(pid >= 0);
    if (pid == 0) {
        int cfd = open("lockfile", O_RDWR);
        if (cfd < 0) _exit(10);
        if (flock(cfd, LOCK_EX | LOCK_NB) != -1 || errno != EWOULDBLOCK) _exit(11);
        close(cfd);
        _exit(0);
    }
    int st = 0;
    CHECK(waitpid(pid, &st, 0) == pid && WIFEXITED(st) && WEXITSTATUS(st) == 0);
    CHECK(flock(fd, LOCK_SH) == 0);
    pid = fork();
    CHECK(pid >= 0);
    if (pid == 0) {
        int cfd = open("lockfile", O_RDWR);
        if (cfd < 0) _exit(12);
        if (flock(cfd, LOCK_SH | LOCK_NB) != 0) _exit(13);
        close(cfd);
        _exit(0);
    }
    CHECK(waitpid(pid, &st, 0) == pid && WIFEXITED(st) && WEXITSTATUS(st) == 0);
    CHECK(flock(fd, LOCK_UN) == 0);

    CHECK(lseek(fd, 0, SEEK_SET) == 0);
    CHECK(lockf(fd, F_LOCK, 8) == 0);
    CHECK(lockf(fd, 99, 8) == -1 && errno == EINVAL);
    pid = fork();
    CHECK(pid >= 0);
    if (pid == 0) {
        if (lseek(fd, 0, SEEK_SET) != 0) _exit(20);
        if (lockf(fd, F_TEST, 8) != -1 || errno != EACCES) _exit(21);
        if (lockf(fd, F_TLOCK, 8) != -1 || (errno != EAGAIN && errno != EACCES)) _exit(22);
        if (lseek(fd, 8, SEEK_SET) != 8) _exit(23);
        if (lockf(fd, F_TEST, 8) != 0) _exit(24);
        _exit(0);
    }
    CHECK(waitpid(pid, &st, 0) == pid && WIFEXITED(st) && WEXITSTATUS(st) == 0);
    CHECK(lseek(fd, 0, SEEK_SET) == 0);
    CHECK(lockf(fd, F_ULOCK, 8) == 0);
    /* Test blocking F_LOCK cancellation while child holds lock */
    int go[2], done[2];
    CHECK(pipe(go) == 0 && pipe(done) == 0);
    pid = fork();
    CHECK(pid >= 0);
    if (pid == 0) {
        close(go[0]); close(done[1]);
        int cfd = open("lockfile", O_RDWR);
        if (cfd < 0 || lockf(cfd, F_LOCK, 16) != 0) _exit(30);
        if (write(go[1], "G", 1) != 1) _exit(31);
        char b;
        if (read(done[0], &b, 1) < 0) _exit(32);
        close(cfd);
        _exit(0);
    }
    close(go[1]); close(done[0]);
    char b;
    CHECK(read(go[0], &b, 1) == 1);
    close(go[0]);
    int rpipe[2];
    CHECK(pipe(rpipe) == 0);
    struct lock_ctx lctx = {fd, rpipe[1]};
    pthread_t lth;
    CHECK(pthread_create(&lth, NULL, lock_waiter, &lctx) == 0);
    CHECK(read(rpipe[0], &b, 1) == 1);
    close(rpipe[0]); close(rpipe[1]);
    struct timespec wait_ts = {0, 10000000};
    nanosleep(&wait_ts, NULL);
    CHECK(pthread_cancel(lth) == 0);
    void *lret = NULL;
    CHECK(pthread_join(lth, &lret) == 0 && lret == PTHREAD_CANCELED);
    CHECK(write(done[1], "D", 1) == 1);
    close(done[1]);
    CHECK(waitpid(pid, &st, 0) == pid && st == 0);
    printf("locks=ok\n");

    /* posix_fallocate, posix_fadvise, msync, mlock/munlock, madvise, posix_madvise */
    errno = EXDEV;
    CHECK(posix_fallocate(fd, 0, 8192) == 0 && errno == EXDEV);
    struct stat sb;
    CHECK(fstat(fd, &sb) == 0 && sb.st_size == 8192);
    CHECK(posix_fallocate(fd, -1, 10) == EINVAL && errno == EXDEV);
    CHECK(posix_fallocate(fd, 0, 0) == EINVAL && errno == EXDEV);
    CHECK(posix_fallocate(-1, 0, 16) == EBADF && errno == EXDEV);
    CHECK(posix_fadvise(fd, 0, 8192, POSIX_FADV_SEQUENTIAL) == 0 && errno == EXDEV);
    CHECK(posix_fadvise(-1, 0, 16, POSIX_FADV_NORMAL) == EBADF && errno == EXDEV);
    void *fm = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    CHECK(fm != MAP_FAILED);
    ((char *)fm)[0] = 'Z';
    CHECK(msync(fm, 4096, MS_SYNC) == 0);
    CHECK(munmap(fm, 4096) == 0);
    char *am = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    CHECK(am != MAP_FAILED);
    am[0] = 73;
    CHECK(madvise(am, 4096, MADV_SEQUENTIAL) == 0);
    errno = EXDEV;
    CHECK(posix_madvise(am, 4096, POSIX_MADV_WILLNEED) == 0 && errno == EXDEV);
    CHECK(posix_madvise(am, 4096, POSIX_MADV_DONTNEED) == 0 && errno == EXDEV);
    CHECK(am[0] == 73);
    CHECK(posix_madvise(am, 4096, 99) == EINVAL && errno == EXDEV);
    if (mlock(am, 4096) == 0) CHECK(munlock(am, 4096) == 0);
    CHECK(munmap(am, 4096) == 0);
    close(fd);
    CHECK(unlink("lockfile") == 0);
    sync();
    printf("vm=ok\n");

    /* statvfs, fstatvfs, pathconf, fpathconf, confstr */
    struct statvfs v1, v2;
    int dfd = open(".", O_RDONLY | O_DIRECTORY);
    CHECK(dfd >= 0);
    CHECK(statvfs(".", &v1) == 0 && fstatvfs(dfd, &v2) == 0);
    CHECK(v1.f_bsize > 0 && v1.f_bsize == v2.f_bsize && v1.f_frsize == v2.f_frsize);
    CHECK(v1.f_namemax >= 255 && v1.f_namemax == v2.f_namemax);
    CHECK(statvfs("no-such-entry", &v1) == -1 && errno == ENOENT);
    CHECK(fstatvfs(-1, &v2) == -1 && errno == EBADF);

    long nm1 = pathconf(".", _PC_NAME_MAX), nm2 = fpathconf(dfd, _PC_NAME_MAX);
    CHECK(nm1 >= 255 && nm1 == nm2 && nm1 == (long)v1.f_namemax);
    CHECK(pathconf(".", _PC_PATH_MAX) >= 4096 && fpathconf(dfd, _PC_PIPE_BUF) >= 512);
    CHECK(pathconf(".", _PC_NO_TRUNC) == 1 && fpathconf(dfd, _PC_FILESIZEBITS) >= 32);
#ifndef MUSL
    /* musl 1.2.5 ignores path and fd in pathconf/fpathconf. */
    CHECK(pathconf("no-such-entry", _PC_NAME_MAX) == -1 && errno == ENOENT);
    CHECK(fpathconf(-1, _PC_NAME_MAX) == -1 && errno == EBADF);
#endif
    CHECK(pathconf(".", 9999) == -1 && errno == EINVAL);
    close(dfd);

    size_t need = confstr(_CS_PATH, NULL, 0);
    CHECK(need > 1 && need < 128);
    char cs[128], cshort[5];
    CHECK(confstr(_CS_PATH, cshort, sizeof(cshort)) == need);
    CHECK(cshort[4] == '\0' && strlen(cshort) == 4);
    CHECK(confstr(_CS_PATH, cs, sizeof(cs)) == need);
    CHECK(strncmp(cshort, cs, 4) == 0 && strcmp(cs, "/bin:/usr/bin") == 0);
    errno = 0;
    CHECK(confstr(9999, cs, sizeof(cs)) == 0 && errno == EINVAL);
    printf("vfs_conf=%zu:%s\n", need, cs);

    /* scandir + alphasort */
    CHECK(mkdir("scan", 0700) == 0);
    const char *files[] = {"scan/zeta", "scan/alpha", "scan/mid", "scan/.hidden"};
    for (size_t i = 0; i < 4; i++) {
        int f = open(files[i], O_CREAT | O_WRONLY, 0600);
        CHECK(f >= 0 && close(f) == 0);
    }
    struct dirent **list = NULL;
    int n = scandir("scan", &list, no_dots, alphasort);
    CHECK(n == 3 && list != NULL);
    printf("scandir:%s,%s,%s\n", list[0]->d_name, list[1]->d_name, list[2]->d_name);
    for (int i = 0; i < n; i++) free(list[i]);
    free(list);
    struct dirent **badlist = NULL;
    CHECK(scandir("scan-missing", &badlist, NULL, alphasort) == -1 && errno == ENOENT);
    for (size_t i = 0; i < 4; i++) CHECK(unlink(files[i]) == 0);
    CHECK(rmdir("scan") == 0);

    /* ftw & nftw: deep tree with nopenfd=1, symlinks, cycle, dangling link, FTW_PHYS, FTW_DEPTH, FTW_CHDIR, early stop */
    CHECK(mkdir("w", 0700) == 0);
    CHECK(mkdir("w/a", 0700) == 0);
    CHECK(mkdir("w/a/b", 0700) == 0);
    CHECK(mkdir("w/a/b/c", 0700) == 0);
    int wf = open("w/a/b/c/leaf", O_CREAT | O_WRONLY, 0600);
    CHECK(wf >= 0 && close(wf) == 0);
    CHECK(symlink("../..", "w/a/b/loop") == 0);
    CHECK(symlink("missing-target", "w/broken") == 0);

    char before_cwd[4096], after_cwd[4096];
    CHECK(getcwd(before_cwd, sizeof(before_cwd)) != NULL);

    /* 1. FTW_PHYS + FTW_DEPTH (portable across glibc, musl and npklibc) */
    memset(&gwalk, 0, sizeof(gwalk));
    CHECK(nftw("w", record_nftw, 8, FTW_PHYS | FTW_DEPTH) == 0);
    CHECK(gwalk.count == 7);
    /* Post-order: leaf must appear before its parent c, and root w must be last with FTW_DP */
    CHECK(strcmp(gwalk.items[gwalk.count - 1], "w") == 0 && gwalk.types[gwalk.count - 1] == FTW_DP);
    const char *ptrs[32];
    char tags[32][80];
    for (int i = 0; i < gwalk.count; i++) {
        snprintf(tags[i], sizeof(tags[i]), "%s:%s:%d:%d",
                 gwalk.items[i], type_tag(gwalk.types[i]), gwalk.bases[i], gwalk.levels[i]);
        ptrs[i] = tags[i];
    }
    qsort(ptrs, (size_t)gwalk.count, sizeof(ptrs[0]), cmp_rec);
    printf("nftw_phys:");
    for (int i = 0; i < gwalk.count; i++) printf(" %s", ptrs[i]);
    printf("\n");

    /* FTW_CHDIR and nopenfd=1 descriptor eviction on glibc and npklibc (musl 1.2.5 ignores FTW_CHDIR
       and stops descending when nopenfd is smaller than tree depth). */
#ifndef MUSL
    memset(&gwalk, 0, sizeof(gwalk));
    gwalk.check_chdir = 1;
    CHECK(nftw("w", record_nftw, 1, FTW_PHYS | FTW_DEPTH | FTW_CHDIR) == 0);
    CHECK(getcwd(after_cwd, sizeof(after_cwd)) != NULL && strcmp(before_cwd, after_cwd) == 0);
    CHECK(gwalk.count == 7);
#endif

    /* 2. Logical walk (no FTW_PHYS): cycle does not loop forever, broken symlink -> FTW_SLN */
    memset(&gwalk, 0, sizeof(gwalk));
    CHECK(nftw("w", record_nftw, 8, 0) == 0);
    int saw_sln = 0, saw_leaf = 0;
    for (int i = 0; i < gwalk.count; i++) {
        if (strcmp(gwalk.items[i], "w/broken") == 0 && gwalk.types[i] == FTW_SLN) saw_sln = 1;
        if (strcmp(gwalk.items[i], "w/a/b/c/leaf") == 0 && gwalk.types[i] == FTW_F) saw_leaf = 1;
    }
    CHECK(saw_sln && saw_leaf);
    printf("nftw_logical=ok\n");

    /* 3. Early stop restores CWD */
    memset(&gwalk, 0, sizeof(gwalk));
    gwalk.stop_at = 2;
    CHECK(nftw("w", record_nftw, 8, FTW_PHYS | FTW_CHDIR) == 77);
    CHECK(getcwd(after_cwd, sizeof(after_cwd)) != NULL && strcmp(before_cwd, after_cwd) == 0);

    /* 4. Legacy ftw */
    memset(&gwalk, 0, sizeof(gwalk));
    CHECK(ftw("w/a/b/c", record_ftw, 4) == 0 && gwalk.count == 2);
    CHECK(nftw("w-missing", record_nftw, 2, 0) == -1 && errno == ENOENT);

    CHECK(unlink("w/broken") == 0 && unlink("w/a/b/loop") == 0 && unlink("w/a/b/c/leaf") == 0);
    CHECK(rmdir("w/a/b/c") == 0 && rmdir("w/a/b") == 0 && rmdir("w/a") == 0 && rmdir("w") == 0);

    /* getopt_long & getopt_long_only */
    int flag = 0;
    struct option opts[] = {
        {"verbose", no_argument, &flag, 7},
        {"version", no_argument, NULL, 'V'},
        {"opt", optional_argument, NULL, 'o'},
        {"required", required_argument, NULL, 'r'},
        {0, 0, 0, 0}
    };
    char *av1[] = {"p", "pos1", "--verb", "--opt=42", "--req", "val", "pos2", "-ab", "x", "--", "--lit", NULL};
    optind = 1; opterr = 0;
    int li = -1, c;
    printf("gl1:");
    while ((c = getopt_long(11, av1, "ab:", opts, &li)) != -1) {
        printf(" %d:%d:%d:%s", c, flag, li, optarg ? optarg : "-");
        li = -1;
    }
    printf(" | rem=%d", optind);
    for (int i = optind; i < 11; i++) printf(" %s", av1[i]);
    printf("\n");

    /* Ambiguous prefix "--ver" matches both verbose and version -> '?' */
    char *av2[] = {"p", "--ver", "--verbose=bad", "--required", NULL};
    optind = 0; opterr = 0;
    int r_amb = getopt_long(4, av2, ":a", opts, NULL);
    int r_unexp = getopt_long(4, av2, ":a", opts, NULL);
    int r_miss = getopt_long(4, av2, ":a", opts, NULL);
    CHECK(r_amb == '?' && r_unexp == '?' && r_miss == ':');

    /* POSIX '+' stop mode */
    char *av3[] = {"p", "first", "--version", NULL};
    optind = 0; opterr = 0;
    CHECK(getopt_long(3, av3, "+a", opts, NULL) == -1 && optind == 1);

    /* getopt_long_only single-dash long option */
    char *av4[] = {"p", "-version", "-opt=9", "-a", NULL};
    optind = 0; opterr = 0;
    int g1 = getopt_long_only(4, av4, "a", opts, NULL);
    int g2 = getopt_long_only(4, av4, "a", opts, NULL);
    const char *g2arg = optarg;
    int g3 = getopt_long_only(4, av4, "a", opts, NULL);
    CHECK(g1 == 'V' && g2 == 'o' && g2arg && strcmp(g2arg, "9") == 0 && g3 == 'a');
    printf("gl_only=ok\n");
    return 0;
}
