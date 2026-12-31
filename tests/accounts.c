/* A private flat file replaces the default path at static link time. */
#define _POSIX_C_SOURCE 200809L
#include <pwd.h>
#include <stddef.h>
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/resource.h>
const char __npk_passwd_path[32]="accounts";
_Static_assert(sizeof(struct passwd)==48 && offsetof(struct passwd,pw_uid)==16 &&
               offsetof(struct passwd,pw_dir)==32, "passwd layout");
#define CHECK(c) do { if (!(c)) _Exit(__LINE__); } while (0)

static void *lookup(void *arg)
{
    (void)arg;
    struct passwd *p=getpwnam("bob");
    CHECK(p && p->pw_uid==4000000000U && p->pw_gid==42);
    CHECK(!*p->pw_gecos && !*p->pw_passwd && !strcmp(p->pw_shell,"/bin/sh"));
    CHECK(getpwuid(4000000000U)==p && !strcmp(p->pw_dir,"/home/bob"));
    return NULL;
}

int main(void)
{
    errno=EDOM;
    struct passwd *p=getpwuid(1234);
    CHECK(p && !strcmp(p->pw_name,"alice") && !strcmp(p->pw_passwd,"x"));
    CHECK(p->pw_gid==5678 && !strcmp(p->pw_gecos,"Alice #1"));
    CHECK(!strcmp(p->pw_dir,"/demo") && !strcmp(p->pw_shell,"/bin/false"));
    pthread_t thread;
    CHECK(!pthread_create(&thread,NULL,lookup,NULL));
    CHECK(!pthread_join(thread,NULL) && !strcmp(p->pw_name,"alice"));
    CHECK(sysconf(_SC_GETPW_R_SIZE_MAX)>0);
    struct passwd out,*answer=&out;
    char buf[256];
    CHECK(!getpwnam_r("missing",&out,buf,sizeof buf,&answer) && !answer);
    CHECK(!getpwuid_r(1234,&out,buf,sizeof buf,&answer) && answer==&out);
    CHECK(!strcmp(out.pw_name,"alice") && out.pw_uid==1234 && out.pw_gid==5678);
    CHECK(out.pw_dir>=buf && out.pw_dir<buf+sizeof buf && !strcmp(out.pw_dir,"/demo"));
    size_t exact=strlen(out.pw_name)+strlen(out.pw_passwd)+strlen(out.pw_gecos)+
                 strlen(out.pw_dir)+strlen(out.pw_shell)+5;
    memset(buf,'!',sizeof buf);
    errno=EDOM;
    CHECK(getpwnam_r("alice",&out,buf,exact-1,&answer)==ERANGE && !answer);
    CHECK(errno==EDOM && buf[exact-1]=='!');
    CHECK(!getpwnam_r("alice",&out,buf,exact,&answer) && answer==&out);
    CHECK(buf[exact]=='!' && !strcmp(out.pw_shell,"/bin/false"));
    CHECK(!getpwnam("bad") && !getpwnam("ALICE"));
    CHECK(!unlink(__npk_passwd_path));
    errno=EDOM;
    CHECK(getpwnam_r("alice",&out,buf,sizeof buf,&answer)==ENOENT && !answer && errno==EDOM);
    CHECK(!getpwuid(1234) && errno==ENOENT);
    struct rlimit lim;
    CHECK(!getrlimit(RLIMIT_NOFILE,&lim));
    lim.rlim_cur=0;
    CHECK(!setrlimit(RLIMIT_NOFILE,&lim));
    errno=EDOM;
    CHECK(getpwuid_r(1234,&out,buf,sizeof buf,&answer)==EMFILE && !answer && errno==EDOM);
    CHECK(!getpwuid(1234) && errno==EMFILE);
    return 0;
}
