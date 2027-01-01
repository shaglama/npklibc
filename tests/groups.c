#define _GNU_SOURCE
#include <pwd.h>
#include <grp.h>
#include <stddef.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"groups line %d\n",__LINE__); _Exit(1); } } while (0)

#ifdef NPK
const char __npk_group_path[32]="group";
const char __npk_passwd_path[32]="passwd";
_Static_assert(sizeof(struct group)==32 && offsetof(struct group,gr_mem)==24,"group layout");
static void *other(void *unused)
{
    struct group *g=getgrgid(21);
    CHECK(g && !strcmp(g->gr_name,"staff") && !g->gr_mem[0]);
    return unused;
}
static void databases(void)
{
    CHECK(sysconf(_SC_GETGR_R_SIZE_MAX)>0);
    struct passwd p,*pp;
    char buf[9000];
    setpwent();
    CHECK(getpwent_r(&p,buf,1,&pp)==ERANGE && !pp);
    CHECK(!getpwent_r(&p,buf,sizeof buf,&pp) && pp==&p && p.pw_uid==100);
    CHECK(getpwnam("ana")->pw_gid==11);
    CHECK(getpwent()->pw_uid==101 && getpwent_r(&p,buf,sizeof buf,&pp)==ENOENT && !pp);
    setpwent();
    CHECK(getpwent()->pw_uid==100);
    endpwent();
    struct group v,*result,*g=getgrnam("build");
    CHECK(g && g->gr_gid==11 && !strcmp(g->gr_mem[0],"ana") && !strcmp(g->gr_mem[1],"bob") && !g->gr_mem[2]);
    pthread_t worker;
    CHECK(!pthread_create(&worker,NULL,other,NULL) && !pthread_join(worker,NULL));
    CHECK(!strcmp(g->gr_name,"build"));
    errno=EDOM;
    CHECK(!getgrnam_r("missing",&v,buf,sizeof buf,&result) && !result && errno==EDOM);
    for (int i=0;i<8;i++) {
        char *b=buf+i;
        size_t n=0;
        memset(buf,'!',sizeof buf);
        for (;n<100;n++) {
            int rc=getgrgid_r(11,&v,b,n,&result);
            if (!rc) break;
            CHECK(rc==ERANGE && !result && b[0]=='!' && b[n]=='!');
        }
        CHECK(n<100 && result==&v && b[n]=='!' && (uintptr_t)v.gr_mem%8==0);
        CHECK((char *)v.gr_mem>=b && (char *)(v.gr_mem+3)<=b+n);
        CHECK(!strcmp(v.gr_mem[0],"ana") && !strcmp(v.gr_mem[1],"bob") && !v.gr_mem[2]);
    }
    setgrent();
    CHECK(getgrent()->gr_gid==11);
    CHECK(!getgrgid(12));
    CHECK(getgrent()->gr_gid==21 && getgrent()->gr_gid==4000000000u);
    CHECK(getgrent_r(&v,buf,3,&result)==ERANGE && !result);
    CHECK(!getgrent_r(&v,buf,sizeof buf,&result) && v.gr_gid==22);
    CHECK(strlen(v.gr_mem[0])==4097 && !v.gr_mem[1]);
    CHECK(getgrent()->gr_gid==11 && !getgrent());
    endgrent();
    gid_t ids[5]={0,0,0,0,101};
    int count=0;
    CHECK(getgrouplist("ana",31,NULL,&count)==-1 && count==3);
    count=2;
    CHECK(getgrouplist("ana",31,ids,&count)==-1 && count==3 && !ids[2]);
    CHECK(getgrouplist("ana",31,ids,&count)==3 && ids[0]==31 && ids[1]==11 && ids[2]==4000000000u);
    count=4;
    CHECK(getgrouplist("bob",11,ids,&count)==1 && count==1 && ids[0]==11 && ids[4]==101);
    CHECK(!unlink("group"));
    CHECK(initgroups("ana",11)==-1 && errno==ENOENT);
    CHECK(setgroups(65537,NULL)==-1 && (errno==EPERM || errno==EINVAL));
    errno=EDOM;
    CHECK(getgrgid_r(11,&v,buf,sizeof buf,&result)==ENOENT && !result && errno==EDOM);
    CHECK(!getgrent() && errno==ENOENT);
    endgrent();
}
#endif

int main(void)
{
    FILE *f=tmpfile();
    CHECK(f);
    char *members[]={"ana","bob",NULL};
    struct group g={"build","x",11,members};
    struct passwd p={"ana","x",100,11,"Ana #1","/home/ana","/bin/sh"};
    CHECK(!putgrent(&g,f) && !putpwent(&p,f));
    rewind(f);
    struct group *gr=fgetgrent(f);
    CHECK(gr && gr->gr_gid==11 && !strcmp(gr->gr_mem[1],"bob") && !gr->gr_mem[2]);
    printf("%s %s %u %s %s\n",gr->gr_name,gr->gr_passwd,gr->gr_gid,gr->gr_mem[0],gr->gr_mem[1]);
    struct passwd *pw=fgetpwent(f);
    CHECK(pw && pw->pw_uid==100 && pw->pw_gid==11);
    printf("%s %s %s %s\n",pw->pw_name,pw->pw_gecos,pw->pw_dir,pw->pw_shell);
#ifdef NPK
    rewind(f);
    char buf[256];
    CHECK(fgetgrent_r(f,&g,buf,1,&gr)==ERANGE && !gr);
    CHECK(!fgetgrent_r(f,&g,buf,sizeof buf,&gr) && g.gr_gid==11);
    CHECK(!fgetpwent_r(f,&p,buf,sizeof buf,&pw) && p.pw_uid==100);
    CHECK(fgetpwent_r(f,&p,buf,sizeof buf,&pw)==ENOENT && !pw);
    long pos=ftell(f);
    p.pw_gecos="bad\nline";
    CHECK(putpwent(&p,f)==-1 && errno==EINVAL && ftell(f)==pos);
    databases();
#endif
    return fclose(f);
}
