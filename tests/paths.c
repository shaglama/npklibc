#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <glob.h>
#include <libgen.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdio.h>
#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)

static int calls, stop;
static int fail_dir(const char *path, int code) {
    if (code!=EACCES || strncmp(path,"moved",5)) _exit(120);
    ++calls;
    return stop;
}

int main(void) {
    char tmp[4096], longname[256], *base = getcwd(NULL, 0);
    CHECK(base && getcwd(tmp, sizeof tmp) && !strcmp(tmp, base));
    CHECK(!getcwd(tmp, 1) && errno == ERANGE);
    CHECK(!mkdir("tree", 0700));
    int dir = open("tree", O_DIRECTORY | O_RDONLY);
    CHECK(dir >= 0 && !mkdirat(dir, "sub", 0700));
    int fd = openat(dir, "sub/z", O_CREAT|O_WRONLY, 0600);
    CHECK(fd >= 0 && !fchmod(fd, 0644) && !fchown(fd, -1, -1));
    CHECK(!fsync(fd) && !fdatasync(fd));
    struct timespec ts[2] = {{100,0}, {200,1}};
    CHECK(!futimens(fd, ts) && !close(fd));
    CHECK(!linkat(dir, "sub/z", dir, "sub/a", 0) && !symlinkat("sub", dir, "alias"));
    CHECK(!fchmodat(dir, "sub/a", 0600, 0) && !fchownat(dir, "sub/a", -1, -1, 0));
    CHECK(!faccessat(dir, "sub/a", R_OK, 0) && readlinkat(dir, "alias", tmp, sizeof tmp) == 3);
    CHECK(!memcmp(tmp, "sub", 3) && !rename("tree", "moved"));
    CHECK(!fchdir(dir) && !chdir(".."));
    CHECK(!link("moved/sub/a", "third") && !chmod("third", 0600) && !chown("third",-1,-1));
    struct stat st;
    CHECK(!stat("third", &st) && st.st_nlink == 3 && st.st_mtim.tv_sec == 200);
    CHECK(!utimensat(AT_FDCWD, "third", ts, 0) && !unlink("third"));
    CHECK(!lchown("moved/alias",-1,-1) && readlink("moved/alias", tmp, 2) == 2);
    char *name = realpath("moved/alias/../sub/a", NULL);
    CHECK(name && !strncmp(name, base, strlen(base)) && !strcmp(name + strlen(base), "/moved/sub/a"));
    free(base); free(name);
    CHECK(!symlink("loop", "loop") && !realpath("loop", tmp) && errno == ELOOP && !unlink("loop"));
    memset(longname, 'v', 255); longname[255] = 0;
    CHECK(!mkfifoat(dir, longname, 0600) && !mkfifo("pipe", 0600) && !unlink("pipe"));
    DIR *d = fdopendir(dir);
    CHECK(d && dirfd(d) == dir);
    struct dirent *e = readdir(d);
    CHECK(e);
    long pos = telldir(d);
    e = readdir(d); CHECK(e);
    strcpy(tmp, e->d_name);
    seekdir(d, pos); e = readdir(d); CHECK(e && !strcmp(tmp, e->d_name));
    rewinddir(d);
    int seen = 0;
    errno = 0;
    while ((e = readdir(d))) if (!strcmp(e->d_name, longname)) ++seen;
    CHECK(seen == 1 && errno == 0 && !unlinkat(dir, longname, 0));
    CHECK(fstatat(dir, longname, &st, 0) == -1 && errno == ENOENT);
    CHECK(!closedir(d) && fcntl(dir,F_GETFD) == -1 && errno == EBADF);
    CHECK(!opendir("moved/sub/z") && errno == ENOTDIR);
    strcpy(tmp, "/one//two///"); CHECK(!strcmp(dirname(tmp), "/one"));
    strcpy(tmp, "/one//two///"); CHECK(!strcmp(basename(tmp), "two"));
    CHECK(!strcasecmp("Az", "aZ") && !strncasecmp("Az!", "aZ?", 2));
    CHECK(!fnmatch("a*[0-9]?", "abcd5z", 0) && !fnmatch("[[:alpha:]][!x]", "Az", 0));
    CHECK(!fnmatch("a\\*b", "a*b", 0) && fnmatch("a\\*b", "a*b", FNM_NOESCAPE));
    CHECK(fnmatch("a/*", "a/.x", FNM_PATHNAME|FNM_PERIOD) && fnmatch("*", "a/b", FNM_PATHNAME));
    CHECK(!fnmatch("*.t?t", "abc.txt", 0) && fnmatch("*.txt", ".txt", FNM_PERIOD));
    CHECK(!mkdir("moved/sub/.hidden",0700));
    glob_t g = {.gl_offs=1};
    CHECK(!glob("moved/s*/*", GLOB_DOOFFS, NULL, &g));
    CHECK(g.gl_pathc == 2 && !g.gl_pathv[0] && !g.gl_pathv[3]);
    CHECK(!strcmp(g.gl_pathv[1], "moved/sub/a") && !strcmp(g.gl_pathv[2], "moved/sub/z"));
    CHECK(!glob("moved/sub/.h*", GLOB_DOOFFS|GLOB_APPEND|GLOB_MARK, NULL, &g));
    CHECK(g.gl_pathc == 3 && !strcmp(g.gl_pathv[3], "moved/sub/.hidden/"));
    globfree(&g);
    CHECK(glob("missing*", 0, NULL, &g) == GLOB_NOMATCH);
    CHECK(!glob("missing*", GLOB_NOCHECK, NULL, &g) && !strcmp(g.gl_pathv[0], "missing*"));
    globfree(&g);
    CHECK(!glob("moved/s*/*",0,fail_dir,&g) && g.gl_pathc==2 && !calls);
    globfree(&g);
    CHECK(!chmod("moved",0100));
    if (access("moved",R_OK)<0) {
        CHECK(!glob("moved/sub/a",0,fail_dir,&g) && g.gl_pathc==1 && !calls);
        globfree(&g);
        stop=1;
        CHECK(glob("moved/*",0,fail_dir,&g)==GLOB_ABORTED && calls==1);
        globfree(&g);
        stop=0;
        CHECK(glob("moved/*",GLOB_NOCHECK,fail_dir,&g)==0 && calls==2);
        CHECK(g.gl_pathc==1 && !strcmp(g.gl_pathv[0],"moved/*"));
        globfree(&g);
        CHECK(glob("moved/*",GLOB_ERR,fail_dir,&g)==GLOB_ABORTED && calls==3);
        globfree(&g);
    }
    CHECK(!chmod("moved",0700));
    CHECK(!rmdir("moved/sub/.hidden") && !unlink("moved/sub/z") && !unlink("moved/sub/a"));
    CHECK(!unlink("moved/alias") && !rmdir("moved/sub") && !rmdir("moved"));
    char *args[] = {"demo", "-abstuff", "-c", "next", "--", "-z", NULL};
    opterr = 0;
    CHECK(getopt(6,args,"ab:c:") == 'a' && getopt(6,args,"ab:c:") == 'b' && !strcmp(optarg,"stuff"));
    CHECK(getopt(6,args,"ab:c:") == 'c' && !strcmp(optarg,"next"));
    CHECK(getopt(6,args,"ab:c:") == -1 && optind == 5);
    optind = 1; args[1] = "-z";
    CHECK(getopt(2,args,":z:") == ':' && optopt == 'z');
    return 0;
}
