#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)
_Static_assert(sizeof(struct stat) == 144 && offsetof(struct stat, st_size) == 48, "Linux LP64");
_Static_assert(offsetof(struct stat, st_mtim) == 88 && sizeof(struct flock) == 32, "layout");

static int descriptors(void)
{
    int p[2];
    CHECK(!pipe(p) && !close(p[0]) && !close(p[1]));
    CHECK(!pipe2(p, O_NONBLOCK | O_CLOEXEC));
    CHECK(fcntl(p[0], F_GETFD) == FD_CLOEXEC && (fcntl(p[1], F_GETFL) & O_NONBLOCK));
    CHECK(lseek(p[0], 0, SEEK_SET) == -1 && errno == ESPIPE);
    char b[4096] = {0};
    CHECK(read(p[0], b, sizeof b) == -1 && errno == EAGAIN);
    int n = fcntl(p[1], F_GETPIPE_SZ);
    CHECK(n >= 4096);
    char *big = calloc(1, n + 4096);
    CHECK(big && write(p[1], big, n + 4096) == n);
    CHECK(write(p[1], b, 1) == -1 && errno == EAGAIN);
    CHECK(read(p[0], big, n + 4096) == n);
    free(big);
    int other = dup(p[1]);
    CHECK(other >= 0 && !fcntl(other, F_GETFD));
    CHECK(!fcntl(other, F_SETFL, 0) && !(fcntl(p[1], F_GETFL) & O_NONBLOCK));
    CHECK(dup2(other, other) == other);
    CHECK(dup3(p[1], other, O_CLOEXEC) == other && fcntl(other, F_GETFD) == FD_CLOEXEC);
    CHECK(!fcntl(other, F_SETFD, 0) && !fcntl(other, F_GETFD));
    int high = fcntl(other, F_DUPFD_CLOEXEC, 40);
    CHECK(high >= 40 && fcntl(high, F_GETFD) == FD_CLOEXEC);
    CHECK(!close(other) && !close(high) && !close(p[1]) && !close(p[0]));
    return 0;
}

int main(void)
{
    int rc = descriptors();
    if (rc) return rc;
    mode_t saved = umask(0027);
    CHECK(!mkdir("work", 0777));
    int dir = open("work", O_RDONLY | O_DIRECTORY);
    CHECK(dir >= 0);
    int fd = openat(dir, "file", O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0666);
    CHECK(fd >= 0 && fcntl(fd, F_GETFD) == FD_CLOEXEC);
    CHECK(open("work/file", O_CREAT | O_EXCL | O_WRONLY, 0600) == -1 && errno == EEXIST);
    struct stat s, t;
    CHECK(!fstat(fd, &s) && S_ISREG(s.st_mode) && (s.st_mode & 0777) == 0640);
    CHECK(!stat("work", &t) && S_ISDIR(t.st_mode) && (t.st_mode & 0777) == 0750);
    struct flock lk = { .l_type = F_WRLCK, .l_whence = SEEK_SET };
    CHECK(!fcntl(fd, F_GETLK, &lk) && lk.l_type == F_UNLCK);
    off_t far = (5L << 30) + 17;
    CHECK(lseek(fd, far, SEEK_SET) == far && write(fd, "X", 1) == 1);
    CHECK(!stat("work/file", &t) && s.st_ino == t.st_ino && t.st_size == far + 1);
    CHECK(t.st_nlink == 1 && t.st_mtim.tv_nsec >= 0 && t.st_mtim.tv_nsec < 1000000000);
    CHECK(!ftruncate(fd, 100) && !close(fd));
    CHECK(!truncate("work/file", 3) && !access("work/file", R_OK));
    CHECK(!symlink("file", "work/link"));
    CHECK(!lstat("work/link", &t) && S_ISLNK(t.st_mode));
    CHECK(!fstatat(dir, "link", &s, AT_SYMLINK_NOFOLLOW) && s.st_ino == t.st_ino);
    CHECK(!fstatat(dir, "link", &s, 0) && S_ISREG(s.st_mode) && s.st_size == 3);
    CHECK(!rename("work/file", "work/new") && access("work/link", F_OK) == -1 && errno == ENOENT);
    CHECK(!unlinkat(dir, "link", 0) && !unlink("work/new"));
    fd = openat(dir, "again", O_CREAT | O_WRONLY, 0755);
    CHECK(fd >= 0 && !close(fd));
    fd = openat(dir, "again", O_RDONLY);
    CHECK(fd >= 0 && !close(fd));
    CHECK(!renameat(dir, "again", dir, "moved") && !remove("work/moved") && !close(dir));
    CHECK(!remove("work"));
    fd = creat("creat", 0600);
    CHECK(fd >= 0 && !close(fd) && !unlink("creat"));
    umask(saved);
    char a[] = "temp-XXXXXX", b[] = "temp-XXXXXX", d[] = "dir-XXXXXX", bad[] = "oops";
    fd = mkstemp(a);
    CHECK(fd >= 0 && !fstat(fd, &s) && (s.st_mode & 0777) == 0600 && !close(fd));
    fd = mkostemp(b, O_CLOEXEC);
    CHECK(fd >= 0 && fcntl(fd, F_GETFD) == FD_CLOEXEC && !close(fd));
    CHECK(strcmp(a, b) && !unlink(a) && !unlink(b));
    CHECK(mkdtemp(d) == d && !rmdir(d));
    CHECK(mkstemp(bad) == -1 && errno == EINVAL);
    return 0;
}
