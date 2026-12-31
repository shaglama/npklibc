/* Walk one directory in byte order. Never follow symbolic links. */
#define _POSIX_C_SOURCE 200809L
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int compare(const void *a, const void *b) {
    return strcmp(*(char *const *)a, *(char *const *)b);
}

static int walk(int fd, const char *prefix) {
    DIR *dir = fdopendir(fd);
    if (!dir) { perror("fdopendir"); close(fd); return 1; }
    size_t n = 0, cap = 0;
    char **names = NULL;
    int rc = 0;
    for (;;) {
        errno = 0;
        struct dirent *entry = readdir(dir);
        if (!entry) {
            if (errno) { perror("readdir"); rc = 1; }
            break;
        }
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, "..")) continue;
        if (n == cap) {
            cap = cap ? cap * 2 : 16;
            char **p = realloc(names, cap * sizeof *p);
            if (!p) { perror("realloc"); rc = 1; break; }
            names = p;
        }
        names[n] = strdup(entry->d_name);
        if (!names[n]) { perror("strdup"); rc = 1; break; }
        ++n;
    }
    if (n) qsort(names, n, sizeof *names, compare);
    for (size_t i = 0; i < n; i++) {
        struct stat st;
        const char *name = names[i];
        if (fstatat(fd, name, &st, AT_SYMLINK_NOFOLLOW)) {
            if (errno != ENOENT) { perror(name); rc = 1; }
            continue;
        }
        int sub = S_ISDIR(st.st_mode);
        if (printf("%c %s%s\n", sub ? 'd' : S_ISLNK(st.st_mode) ? 'l' : 'f', prefix, name) < 0) rc = 1;
        if (sub) {
            size_t size = strlen(prefix) + strlen(name) + 2;
            char *next = malloc(size);
            if (!next) { perror("malloc"); rc = 1; break; }
            snprintf(next, size, "%s%s/", prefix, name);
            int child = openat(fd, name, O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
            if (child >= 0) rc |= walk(child, next);
            else if (errno != ENOENT) { perror(next); rc = 1; }
            free(next);
        }
    }
    for (size_t i = 0; i < n; i++) free(names[i]);
    free(names);
    if (closedir(dir)) rc = 1;
    return rc;
}

int main(int argc, char **argv) {
    if (argc != 2) { fputs("usage: walk directory\n", stderr); return 2; }
    int fd = open(argv[1], O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) { perror(argv[1]); return 1; }
    int result = walk(fd, "");
    return fflush(stdout) ? 1 : result;
}
