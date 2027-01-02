#define _GNU_SOURCE
#include <netdb.h>
#include <arpa/inet.h>
#include <string.h>
#include <stdlib.h>
#include <pthread.h>
#include <sys/resource.h>
#include <errno.h>
#include <unistd.h>
#include <time.h>
#define CHECK(c) do { if (!(c)) _Exit(__LINE__); } while (0)

static void files(void)
{
    struct addrinfo h={0},*list=NULL;
    h.ai_flags=AI_CANONNAME;
    errno=EDOM;
    CHECK(!getaddrinfo("Alias.TEST.","www",&h,&list) && errno==EDOM);
    CHECK(list && !strcmp(list->ai_canonname,"server.test"));
    int seen=0,n=0;
    for (struct addrinfo *p=list;p;p=p->ai_next) {
        char host[64],service[64];
        CHECK(p==list || !p->ai_canonname);
        CHECK(!getnameinfo(p->ai_addr,p->ai_addrlen,host,sizeof host,service,sizeof service,
                           NI_NAMEREQD|(p->ai_socktype==SOCK_DGRAM?NI_DGRAM:0)));
        CHECK(!strcmp(host,"server.test"));
        if (p->ai_socktype==SOCK_DGRAM) {
            CHECK(p->ai_protocol==IPPROTO_UDP && !strcmp(service,"web-udp"));
            CHECK(ntohs(((struct sockaddr_in *)p->ai_addr)->sin_port)==8001);
            seen|=1;
        } else {
            CHECK(p->ai_protocol==IPPROTO_TCP && !strcmp(service,"web"));
            CHECK(ntohs(((struct sockaddr_in *)p->ai_addr)->sin_port)==8000);
            seen|=2;
        }
        CHECK(!getnameinfo(p->ai_addr,p->ai_addrlen,host,sizeof host,NULL,0,NI_NOFQDN));
        CHECK(!strcmp(host,"server"));
        n++;
    }
    /* Only the local domain is redundant. The fixture names test. */
    struct sockaddr_in far={.sin_family=AF_INET,.sin_addr={htonl(0xc0000209)}};
    char full[64];
    CHECK(!getnameinfo((void *)&far,sizeof far,full,sizeof full,NULL,0,NI_NOFQDN));
    CHECK(!strcmp(full,"www.example.net"));
    {
    }
    CHECK(n==4 && seen==3);
    struct addrinfo *tail=list->ai_next;
    list->ai_next=NULL;
    freeaddrinfo(tail);
    CHECK(!strcmp(list->ai_canonname,"server.test"));
    freeaddrinfo(list);
    h.ai_family=AF_INET6;
    h.ai_socktype=SOCK_STREAM;
    h.ai_flags=AI_V4MAPPED;
    CHECK(!getaddrinfo("alias.test","www",&h,&list));
    CHECK(!list->ai_next && !IN6_IS_ADDR_V4MAPPED(&((struct sockaddr_in6 *)list->ai_addr)->sin6_addr));
    freeaddrinfo(list);
    h.ai_flags|=AI_ALL;
    CHECK(!getaddrinfo("alias.test","www",&h,&list));
    CHECK(list->ai_next && !list->ai_next->ai_next);
    CHECK(IN6_IS_ADDR_V4MAPPED(&((struct sockaddr_in6 *)list->ai_next->ai_addr)->sin6_addr));
    freeaddrinfo(list);
    h.ai_flags=AI_V4MAPPED;
    CHECK(!getaddrinfo("v4.test","www",&h,&list));
    CHECK(IN6_IS_ADDR_V4MAPPED(&((struct sockaddr_in6 *)list->ai_addr)->sin6_addr));
    freeaddrinfo(list);
    CHECK(getaddrinfo("alias.test","onlyudp",&h,&list)==EAI_SERVICE);
    CHECK(getaddrinfo("alias.test","missing",&h,&list)==EAI_SERVICE);
    CHECK(getaddrinfo("alias.test","80garbage",&h,&list)==EAI_SERVICE);
    CHECK(getaddrinfo("bad..test","80",&h,&list)==EAI_NONAME);
    h.ai_flags=AI_NUMERICHOST;
    CHECK(getaddrinfo("alias.test","80",&h,&list)==EAI_NONAME);
    CHECK(!getaddrinfo("fe80::123%lo","80",&h,&list));
    char scoped[64];
    CHECK(!getnameinfo(list->ai_addr,list->ai_addrlen,scoped,sizeof scoped,NULL,0,NI_NUMERICHOST));
    CHECK(!strcmp(scoped,"fe80::123%lo"));
    CHECK(!getnameinfo(list->ai_addr,list->ai_addrlen,scoped,sizeof scoped,NULL,0,NI_NUMERICHOST|NI_NUMERICSCOPE));
    CHECK(!strncmp(scoped,"fe80::123%",10) && atoi(scoped+10)==(int)((struct sockaddr_in6 *)list->ai_addr)->sin6_scope_id);
    freeaddrinfo(list);
}

/* Each pass over a file reads every usable row in order. Enumeration and
   keyed lookups share the thread's buffer, but not the position. */
static void rows(void)
{
    for (int pass=0;pass<2;pass++) {
        sethostent(pass);
        struct hostent *h=gethostent();
        CHECK(h && !strcmp(h->h_name,"server.test") && h->h_addrtype==AF_INET && h->h_length==4);
        CHECK(!strcmp(h->h_aliases[0],"alias.test") && !strcmp(h->h_aliases[1],"another") && !h->h_aliases[2]);
        CHECK(h->h_addr_list[0] && !memcmp(h->h_addr,"\xc0\0\2\x08",4) && !h->h_addr_list[1]);
        CHECK((h=gethostbyname("v4.test")) && !strcmp(h->h_name,"v4.test"));
        CHECK((h=gethostent()) && h->h_addrtype==AF_INET && !h->h_aliases[1]);
        CHECK((h=gethostent()) && h->h_addrtype==AF_INET6 && h->h_length==16 && !memcmp(h->h_addr,"\x20\1\x0d\xb8",4));
        if (!pass) continue;
        CHECK((h=gethostent()) && !strcmp(h->h_name,"www.example.net") && !h->h_aliases[0]);
        CHECK((h=gethostent()) && !strcmp(h->h_name,"v4.test"));
        CHECK(!gethostent() && !gethostent());
    }
    endhostent();
    CHECK(gethostent() && (endhostent(),1));

    static const struct { const char *name,*protocol; int port,aliases; } want[]={
        {"web","tcp",8000,2},{"web-udp","udp",8001,2},{"web-stream","sctp",8002,1},{"relay","multipath-tcp",8003,0}};
    struct servent *s;
    for (int pass=0;pass<2;pass++) {
        setservent(pass);
        for (size_t i=0;i<sizeof want/sizeof *want;i++) {
            CHECK((s=getservent()) && !strcmp(s->s_name,want[i].name) && !strcmp(s->s_proto,want[i].protocol));
            CHECK(s->s_port==htons(want[i].port));
            int n=0;
            while (s->s_aliases[n]) n++;
            CHECK(n==want[i].aliases);
        }
        CHECK(!getservent() && !getservent());
    }
    endservent();

    /* A null protocol selects the first record for the name or port. */
    CHECK((s=getservbyname("www","sctp")) && !strcmp(s->s_name,"web-stream") && s->s_port==htons(8002));
    CHECK((s=getservbyname("web-stream",NULL)) && !strcmp(s->s_proto,"sctp") && !strcmp(s->s_aliases[0],"www"));
    CHECK((s=getservbyname("www",NULL)) && !strcmp(s->s_name,"web") && !strcmp(s->s_proto,"tcp"));
    CHECK((s=getservbyport(htons(8003),"multipath-tcp")) && !strcmp(s->s_name,"relay"));
    CHECK(!getservbyname("web-stream","tcp") && !getservbyport(htons(8002),"udp") && !getservbyname("web","TCP"));
}

static void *worker(void *data)
{
    int id=*(int *)data;
    const char *key=id?"v4.test":"alias.test";
    const char *name=id?"v4.test":"server.test";
    for (int i=0;i<32;i++) {
        struct hostent *host=gethostbyname(key);
        CHECK(host && !strcmp(host->h_name,name) && host->h_addrtype==AF_INET);
        CHECK(host->h_length==4 && host->h_addr && !host->h_addr_list[1]);
        struct servent *s=getservbyname("www",id?"udp":"tcp");
        CHECK(s && !strcmp(s->s_aliases[0],"www") && s->s_port==htons(8000+id));
        CHECK(!strcmp(host->h_name,name));
        h_errno=id+1;
        struct timespec wait={0,100000};
        CHECK(!nanosleep(&wait,NULL));
        CHECK(h_errno==id+1 && !strcmp(host->h_name,name) && s->s_port==htons(8000+id));
    }
    return data;
}

int main(void)
{
    files();
    rows();
    int ids[2]={0,1};
    pthread_t t[2];
    for (int i=0;i<2;i++) CHECK(!pthread_create(t+i,NULL,worker,ids+i));
    struct servent *s=getservbyport(htons(8000),"tcp");
    CHECK(s && !strcmp(s->s_name,"web") && !strcmp(s->s_proto,"tcp"));
    struct hostent *a=gethostbyname2("alias.test",AF_INET6);
    CHECK(a && a->h_length==16 && !strcmp(a->h_name,"server.test"));
    struct in6_addr v6;
    CHECK(inet_pton(AF_INET6,"2001:db8::8",&v6)==1 && !memcmp(&v6,a->h_addr,16));
    a=gethostbyaddr(&v6,16,AF_INET6);
    CHECK(a && !strcmp(a->h_name,"server.test") && !memcmp(a->h_addr,&v6,16));
    /* A mapped address has the name of its IPv4 address and keeps its form. */
    CHECK(inet_pton(AF_INET6,"::ffff:192.0.2.7",&v6)==1);
    a=gethostbyaddr(&v6,16,AF_INET6);
    CHECK(a && !strcmp(a->h_name,"v4.test") && a->h_addrtype==AF_INET6 && a->h_length==16 && !memcmp(a->h_addr,&v6,16));
    CHECK(!gethostbyname2("bad..test",AF_INET) && h_errno==HOST_NOT_FOUND);
    CHECK(*hstrerror(h_errno));
    for (int i=0;i<2;i++) CHECK(!pthread_join(t[i],NULL));
    CHECK(!strcmp(s->s_name,"web") && h_errno==HOST_NOT_FOUND);
    for (int i=0;i<3;i++) {
        const char *key=i==0?"web":i==1?"www":"http";
        s=getservbyname(key,"tcp");
        CHECK(s && !strcmp(s->s_name,"web") && s->s_aliases[0] && s->s_aliases[1]);
        CHECK(!strcmp(s->s_aliases[0],"www") && !strcmp(s->s_aliases[1],"http"));
        CHECK(!s->s_aliases[2] && s->s_port==htons(8000));
    }
    // Hold every free slot in the result size class, then leave just
    // one. A two-node request must roll its first allocation back.
    static struct addrinfo *held[4096];
    struct addrinfo one={.ai_family=AF_INET,.ai_socktype=SOCK_STREAM},*result=NULL;
    struct addrinfo two={.ai_family=AF_INET};
    struct rlimit prior;
    CHECK(!getrlimit(RLIMIT_AS,&prior));
    struct rlimit low={1,prior.rlim_max};
    CHECK(!setrlimit(RLIMIT_AS,&low));
    int n=0,rc=0;
    while (n<4096 && !(rc=getaddrinfo("192.0.2.8","80",&one,held+n))) n++;
    CHECK(n>0 && n<4096 && rc==EAI_MEMORY && !held[n]);
    freeaddrinfo(held[--n]);
    CHECK(getaddrinfo("192.0.2.8","80",&two,&result)==EAI_MEMORY && !result);
    CHECK(!getaddrinfo("192.0.2.8","80",&one,&result) && result);
    freeaddrinfo(result);
    while (n) freeaddrinfo(held[--n]);
    CHECK(!setrlimit(RLIMIT_AS,&prior));
    struct rlimit lim;
    CHECK(!getrlimit(RLIMIT_NOFILE,&lim));
    lim.rlim_cur=0;
    CHECK(!setrlimit(RLIMIT_NOFILE,&lim));
    struct addrinfo h={.ai_family=AF_INET,.ai_socktype=SOCK_STREAM},*list=NULL;
    CHECK(getaddrinfo("alias.test","80",&h,&list)==EAI_SYSTEM && errno==EMFILE);
    errno=0;
    CHECK(getaddrinfo("192.0.2.8","www",&h,&list)==EAI_SYSTEM && errno==EMFILE);
    CHECK(!list && !getaddrinfo("192.0.2.8","80",&h,&list));
    freeaddrinfo(list);
    return 0;
}
