#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <ftw.h>
#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/utsname.h>
#include <unistd.h>

struct list {
    char **items;
    size_t count, cap;
    int hidden;
    int depth_mode;
};

static struct list glist;

static int cmp_str(const void *a, const void *b) {
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

static int push_line(const char *tag, const char *path) {
    if (glist.count == glist.cap) {
        size_t next = glist.cap ? glist.cap * 2 : 32;
        char **p = realloc(glist.items, next * sizeof(*p));
        if (!p) return -1;
        glist.items = p;
        glist.cap = next;
    }
    size_t len = strlen(tag) + 1 + strlen(path) + 1;
    char *line = malloc(len);
    if (!line) return -1;
    char *end = stpcpy(line, tag);
    *end++ = ' ';
    stpcpy(end, path);
    glist.items[glist.count++] = line;
    return 0;
}

static int walk_cb(const char *path, const struct stat *sb, int type, struct FTW *fb) {
    (void)sb;
    const char *base = path + fb->base;
    if (!glist.hidden && fb->level > 0 && base[0] == '.') return 0;
    const char *tag = "f";
    if (type == FTW_D) tag = "d";
    else if (type == FTW_DP) tag = "dp";
    else if (type == FTW_DNR) tag = "dnr";
    else if (type == FTW_SL) tag = "l";
    else if (type == FTW_SLN) tag = "b";
    else if (type == FTW_NS) tag = "?";
    return push_line(tag, path) ? 1 : 0;
}

static int filter_visible(const struct dirent *e) {
    return e->d_name[0] != '.';
}

static int filter_all(const struct dirent *e) {
    return strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0;
}

int main(int argc, char **argv) {
    int flat = 0, phys = 0, depth = 0, hidden = 0, show_fs = 0;
    static const struct option opts[] = {
        {"flat", no_argument, NULL, 'f'},
        {"physical", no_argument, NULL, 'p'},
        {"depth", no_argument, NULL, 'd'},
        {"hidden", no_argument, NULL, 'a'},
        {"fs", no_argument, NULL, 'F'},
        {NULL, 0, NULL, 0}
    };
    int c;
    while ((c = getopt_long(argc, argv, "fpda", opts, NULL)) != -1) {
        if (c == 'f') flat = 1;
        else if (c == 'p') phys = 1;
        else if (c == 'd') depth = 1;
        else if (c == 'a') hidden = 1;
        else if (c == 'F') show_fs = 1;
        else {
            fprintf(stderr, "usage: manifest [--flat] [--physical] [--depth] [--hidden] [--fs] [path]\n");
            return 2;
        }
    }
    const char *target = optind < argc ? argv[optind] : ".";
    if (show_fs) {
        struct utsname u;
        struct statvfs v;
        if (uname(&u) != 0 || statvfs(target, &v) != 0) {
            perror(target);
            return 1;
        }
        long nmax = pathconf(target, _PC_NAME_MAX);
        char cs[128] = "";
        size_t need = confstr(_CS_PATH, cs, sizeof(cs));
        if (nmax < 0 || need == 0 || need > sizeof(cs)) {
            perror(target);
            return 1;
        }
        const char *colon = strchrnul(cs, ':');
        printf("fs %s namemax=%ld firstpath=%.*s\n", u.sysname, nmax, (int)(colon - cs), cs);
    }
    if (flat) {
        struct dirent **entries = NULL;
        int n = scandir(target, &entries, hidden ? filter_all : filter_visible, alphasort);
        if (n < 0) {
            perror(target);
            return 1;
        }
        for (int i = 0; i < n; i++) {
            printf("%s\n", entries[i]->d_name);
            free(entries[i]);
        }
        free(entries);
        return 0;
    }
    glist.hidden = hidden;
    glist.depth_mode = depth;
    int flags = (phys ? FTW_PHYS : 0) | (depth ? FTW_DEPTH : 0);
    int rc = nftw(target, walk_cb, 16, flags);
    if (rc != 0) {
        if (rc < 0) perror(target);
        else fprintf(stderr, "manifest: walk aborted\n");
        for (size_t i = 0; i < glist.count; i++) free(glist.items[i]);
        free(glist.items);
        return 1;
    }
    qsort(glist.items, glist.count, sizeof(glist.items[0]), cmp_str);
    for (size_t i = 0; i < glist.count; i++) {
        printf("%s\n", glist.items[i]);
        free(glist.items[i]);
    }
    free(glist.items);
    return 0;
}
