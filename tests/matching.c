/* Name matching and path results. fnmatch is checked against a plain
   recursive matcher, and the rest against results glibc and musl share. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <ftw.h>
#include <getopt.h>
#include <glob.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>
#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)

static int low(int c, int flags) { return flags&FNM_CASEFOLD && c>='A' && c<='Z' ? c+32 : c; }
static int plain(const char *p, const char *s, const char *all, int flags) {
    int path=flags&FNM_PATHNAME, c=*s;
    int lead=c=='.' && flags&FNM_PERIOD && (s==all || (path && s[-1]=='/'));
    if (!*p) return !c || (c=='/' && flags&FNM_LEADING_DIR);
    if (*p=='*') {
        if (lead) return 0;
        return plain(p+1, s, all, flags) || (c && !(path && c=='/') && plain(p, s+1, all, flags));
    }
    if (!c) return 0;
    if (*p=='?') return !lead && !(path && c=='/') && plain(p+1, s+1, all, flags);
    if (*p=='[') {
        int not=p[1]=='!', hit=0;
        for (p+=1+not; *p!=']'; p++) hit|=low(*p, flags)==low(c, flags);
        return !lead && !(path && c=='/') && hit!=not && plain(p+1, s+1, all, flags);
    }
    if (*p=='\\' && !(flags&FNM_NOESCAPE)) ++p;
    return low(*p, flags)==low(c, flags) && plain(p+1, s+1, all, flags);
}
static unsigned seed=1;
static unsigned pick(unsigned n) { seed=seed*1103515245u+12345u; return (seed>>16)%n; }
static int random_names(void) {
    static const char *const parts[]={"*", "*", "*", "?", "a", "b", "B", ".", "/", "[ab]", "[!a]", "\\b"};
    static const int modes[]={0, FNM_PATHNAME, FNM_PERIOD, FNM_PATHNAME|FNM_PERIOD, FNM_CASEFOLD,
                              FNM_LEADING_DIR, FNM_PATHNAME|FNM_LEADING_DIR};
    for (int i=0; i<200000; i++) {
        char p[64]="", s[16];
        for (int n=pick(7); n>0; n--) strcat(p, parts[pick(12)]);
        int n=pick(13);
        for (int j=0; j<n; j++) s[j]="aaabbAB./"[pick(9)];
        s[n]=0;
        int flags=modes[pick(7)];
        CHECK(!fnmatch(p, s, flags)==!!plain(p, s, s, flags));
    }
#if defined NPK || defined __GLIBC__
    CHECK(fnmatch("*a\\", "ba\\", 0)==FNM_NOMATCH && !fnmatch("*[a", "x[a", 0) && !fnmatch("*a\\", "ba\\", FNM_NOESCAPE));
#endif
    return 0;
}

static int names(const char *pattern, int flags, const char *want) {
    glob_t g;
    char all[512]="";
    if (glob(pattern, flags, NULL, &g)) return 0;
    for (size_t i=0; i<g.gl_pathc; i++) { strcat(all, g.gl_pathv[i]); strcat(all, " "); }
    globfree(&g);
    return !strcmp(all, want);
}
static int patterns(void) {
    CHECK(!mkdir("d1", 0700) && !mkdir("d1/.in", 0700) && !close(creat("d1/f", 0600)) && !close(creat("f", 0600)));
    /* GLOB_PERIOD lists . and .. but does not walk through them. */
    CHECK(names("*", GLOB_PERIOD, ". .. d1 f ") && names("*/", GLOB_PERIOD, "d1/ "));
    CHECK(names("*/f", GLOB_PERIOD, "d1/f ") && names("*/*", GLOB_PERIOD, "d1/. d1/.. d1/.in d1/f "));
    CHECK(names("d1//f", 0, "d1//f ") && names("d*//f", 0, "d1//f ") && names("./d1///*", 0, "./d1///f "));
    CHECK(names("d1/.*/", 0, "d1/../ d1/./ d1/.in/ "));
    CHECK(!unlink("f") && !unlink("d1/f") && !rmdir("d1/.in"));
    return 0;
}

static int kinds[8];
static int visit(const char *p, const struct stat *s, int kind, struct FTW *f) {
    (void)p; (void)s; (void)f;
    ++kinds[kind];
    return 0;
}
static int walks(void) {
    CHECK(!mkdir("d1/sub", 0700) && !chmod("d1/sub", 0));
    memset(kinds, 0, sizeof kinds);
    CHECK(!nftw("d1", visit, 20, FTW_PHYS) && kinds[FTW_D]+kinds[FTW_DNR]==2);
    if (access("d1/sub", R_OK)) CHECK(kinds[FTW_DNR]==1);
    /* Running out of descriptors is not a property of the directory. */
    struct rlimit keep, r;
    int next=dup(0);
    CHECK(next>=0 && !close(next) && !getrlimit(RLIMIT_NOFILE, &keep));
    r=keep;
    r.rlim_cur=next;
    CHECK(!setrlimit(RLIMIT_NOFILE, &r));
    int rc=nftw("d1", visit, 20, FTW_PHYS), why=errno;
    CHECK(!setrlimit(RLIMIT_NOFILE, &keep) && rc==-1 && why==EMFILE);
    CHECK(!rmdir("d1/sub") && !rmdir("d1"));
    return 0;
}

static int paths(void) {
    char b[4096], name[64];
    int home=open(".", O_RDONLY|O_DIRECTORY), p[2];
    CHECK(home>=0 && !pipe(p) && snprintf(name, sizeof name, "/proc/self/fd/%d", p[0])>0);
    CHECK(!realpath(name, NULL) && errno==ENOENT && !realpath(NULL, b) && errno==EINVAL);
    CHECK(!close(p[0]) && !close(p[1]) && !mkdir("gone", 0700) && !chdir("gone") && !rmdir("../gone"));
    CHECK(!getcwd(b, sizeof b) && errno==ENOENT && !realpath(".", b) && errno==ENOENT);
    CHECK(!fchdir(home) && !close(home));
    CHECK(!close(creat("x (deleted)", 0600)) && realpath("./x (deleted)", b) && !strcmp(strrchr(b, '/'), "/x (deleted)"));
    CHECK(!unlink("x (deleted)"));
    return 0;
}

static const struct option table[]={
    {"all", 0, 0, 1000}, {"color", 2, 0, 'c'}, {"colour", 2, 0, 'c'}, {"file", 1, 0, 'f'},
    {"foo", 1, 0, 2001}, {"verbose", 0, 0, 'v'}, {"version", 0, 0, 'V'}, {0, 0, 0, 0}};
static int parse(int only, const char *word, const char *next, int want, const char *arg, int used) {
    char a[32], b[32], *argv[]={"demo", a, b, NULL};
    strcpy(a, word);
    strcpy(b, next);
    optind=0;
    opterr=0;
    optarg=NULL;
    int rc=(only ? getopt_long_only : getopt_long)(3, argv, "abf:c::", table, NULL);
    return rc==want && optind==1+used && (arg ? optarg && !strcmp(optarg, arg) : !optarg);
}
static int options(void) {
    /* One letter means the short option, and an unknown word is one error. */
    CHECK(parse(1, "-a", "-b", 'a', NULL, 1) && parse(1, "-f", "q", 'f', "q", 2));
    CHECK(parse(1, "-all", "x", 1000, NULL, 1) && parse(1, "-al", "x", 1000, NULL, 1));
    CHECK(parse(1, "-file", "q", 'f', "q", 2) && parse(1, "-foo=1", "x", 2001, "1", 1));
    CHECK(parse(1, "-z", "x", '?', NULL, 1) && parse(1, "-c", "-b", 'c', NULL, 1));
#if defined NPK || defined __GLIBC__
    CHECK(parse(1, "-zab", "x", '?', NULL, 1) && parse(1, "-ver", "x", '?', NULL, 1));
#endif
    CHECK(parse(0, "-zab", "x", '?', NULL, 0) && parse(0, "--ver", "x", '?', NULL, 1));
#if defined NPK || defined __GLIBC__
    /* Equivalent options share a prefix without conflict. */
    CHECK(parse(0, "--col", "x", 'c', NULL, 1) && parse(0, "--colo=red", "x", 'c', "red", 1));
#endif
    return 0;
}

int main(void) {
    int line;
    (void)((line=random_names()) || (line=patterns()) || (line=walks()) || (line=paths()) || (line=options()));
    return line;
}
