/* System log and console output. The private paths are only replaced in
   static links, so other builds print one fmtmsg message and stop. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <fmtmsg.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <syslog.h>
#include <time.h>
#include <unistd.h>
#define CHECK(x) do { if (!(x)) { printf("logs line %d: %s\n",__LINE__,strerror(errno)); fflush(stdout); _Exit(1); } } while (0)

static void printed(void)
{
    CHECK(dup2(1,2)==2);
    CHECK(fmtmsg(MM_PRINT,"UX:cat",MM_ERROR,"illegal option",MM_NULLACT,MM_NULLTAG)==MM_OK);
    CHECK(fmtmsg(MM_PRINT,"UX:cat",MM_INFO,"text",MM_NULLACT,MM_NULLTAG)==MM_OK);
}

#ifdef NPK
const char __npk_log_path[32]="log";
const char __npk_console_path[32]="console";
static char got[40000];

static int daemon_socket(void)
{
    struct sockaddr_un a={AF_UNIX,"log"};
    CHECK(!unlink("log") || errno==ENOENT);
    int s=socket(AF_UNIX,SOCK_DGRAM|SOCK_CLOEXEC,0);
    CHECK(s>=0 && !bind(s,(struct sockaddr *)&a,sizeof a));
    return s;
}
static ssize_t receive(int s)
{
    struct pollfd p={s,POLLIN,0};
    if (poll(&p,1,2000)!=1) return -1;
    ssize_t n=recv(s,got,sizeof got-1,0);
    got[n<0?0:n]=0;
    return n;
}
static const char *console(void)
{
    int f=open("console",O_RDWR);
    CHECK(f>=0);
    ssize_t n=read(f,got,sizeof got-1);
    CHECK(n>=0 && !ftruncate(f,0) && !close(f));
    got[n]=0;
    return got;
}
static int next_descriptor(void)
{
    int f=dup(1);
    CHECK(f>=0 && !close(f));
    return f;
}

static void delivery(void)
{
    /* Local time, in the C spelling whatever the locale is. */
    CHECK(!setenv("TZ","XYZ-5:30",1));
    int s=daemon_socket(),spare=next_descriptor();
    /* The program's own name stands in for a missing tag. */
    char name[32]="",line[64];
    FILE *f=fopen("/proc/self/comm","r");
    CHECK(f && fscanf(f,"%31s",name)==1 && !fclose(f));
    for (int pid=0;pid<2;pid++) {
        if (pid) openlog(NULL,LOG_PID,LOG_USER);
        syslog(LOG_INFO,"early");
        snprintf(line,sizeof line,pid?"%s[%d]: early":"%s: early",name,getpid());
        CHECK(receive(s)>0 && !strcmp(got+4+16,line));
    }
    openlog("app",LOG_PID,LOG_DAEMON);
    errno=ENOENT;
    syslog(LOG_ERR,"hi %d %m 100%%",5);
    CHECK(errno==ENOENT && receive(s)>0);
    time_t now=time(NULL);
    struct tm t=*localtime(&now);
    char want[80],*tail;
    CHECK(!strncmp(got,"<27>",4));
    tail=strptime(got+4,"%b %e %H:%M:%S ",&t);
    CHECK(tail==got+4+16);
    t.tm_isdst=-1;
    CHECK(llabs((long long)(now-mktime(&t)))<60);
    snprintf(want,sizeof want,"app[%d]: hi 5 No such file or directory 100%%",getpid());
    CHECK(!strcmp(tail,want));

    /* Long messages and tags arrive whole. */
    static char text[20001],tag[301];
    memset(text,'x',20000);
    memset(tag,'t',300);
    syslog(LOG_ERR,"%s",text);
    CHECK(receive(s)==(ssize_t)(20+strcspn(want," ")+1+20000) && strspn(strchr(got,'x'),"x")==20000);
    closelog();
    openlog(tag,0,LOG_USER);
    syslog(LOG_INFO,"end");
    CHECK(receive(s)>0 && strspn(strchr(got,'t'),"t")>=300 && !strcmp(got+strlen(got)-5,": end"));

    /* A restarted daemon has a new socket. */
    for (int i=0;i<3;i++) {
        CHECK(!close(s));
        s=daemon_socket();
        syslog(LOG_INFO,"again %d",i);
        CHECK(receive(s)>0 && got[strlen(got)-1]=='0'+i);
    }
    /* The program reused the log's descriptor for a file of its own. */
    closelog();
    int mine=next_descriptor();
    openlog("app",LOG_NDELAY,LOG_USER);
    CHECK(!close(mine) && open("mine",O_RDWR|O_CREAT|O_EXCL,0600)==mine);
    syslog(LOG_INFO,"moved");
    CHECK(receive(s)>0 && strstr(got,"app: moved"));
    CHECK(!lseek(mine,0,SEEK_END) && !close(mine));
    closelog();
    CHECK(next_descriptor()==spare && !close(s));
}

enum { BURST=400 };
static void *slow(void *arg)
{
    int s=*(int *)arg,n=0;
    nanosleep(&(struct timespec){0,100000000},NULL);
    while (n<BURST && receive(s)>0) {
        CHECK(atoi(strrchr(got,' ')+1)==n);
        n++;
    }
    *(int *)arg=n;
    return NULL;
}
static void burst(void)
{
    int s=daemon_socket(),n=s,spare=next_descriptor();
    pthread_t t;
    openlog("app",0,LOG_USER);
    CHECK(!pthread_create(&t,NULL,slow,&n));
    for (int i=0;i<BURST;i++) syslog(LOG_INFO,"number %d",i);
    CHECK(!pthread_join(t,NULL) && n==BURST);
    closelog();
    CHECK(next_descriptor()==spare && !close(s) && !unlink("log"));
}

static void fallback(void)
{
    int f=open("console",O_WRONLY|O_CREAT|O_EXCL,0600);
    CHECK(f>=0 && !close(f));
    openlog("app",0,LOG_USER);
    syslog(LOG_ERR,"nobody listens");
    CHECK(!*console());
    closelog();
    openlog("app",LOG_CONS,LOG_USER);
    syslog(LOG_ERR,"to console");
    CHECK(strstr(console(),"app: to console") && got[strlen(got)-1]=='\n' && !strchr(got,'<'));
    closelog();

    /* MSGVERB only selects what goes to the standard error. */
    CHECK(!setenv("MSGVERB","text",1));
    CHECK(fmtmsg(MM_PRINT|MM_CONSOLE,"UX:cat",MM_ERROR,"illegal option","refer to cat","UX:cat:001")==MM_OK);
    CHECK(!strcmp(console(),"UX:cat: ERROR: illegal option\nTO FIX: refer to cat  UX:cat:001\n"));
    CHECK(!unlink("console") && fmtmsg(MM_CONSOLE,"UX:cat",MM_ERROR,"x","y","UX:cat:001")==MM_NOCON);
    CHECK(!unsetenv("MSGVERB"));
}
#endif

int main(void)
{
    printed();
#ifdef NPK
    /* Keep the transcript equal: what follows prints only on failure. */
    int null=open("/dev/null",O_WRONLY);
    CHECK(null>=0 && dup2(null,2)==2 && !close(null));
    delivery();
    burst();
    fallback();
#endif
    return 0;
}
