/* Print the result of each name query given as an argument, one line per query.
   "-" stands for a null string. tests/names_checks.py compares three libraries. */
#define _GNU_SOURCE
#include <netdb.h>
#include <net/if.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *word[8];
static const char *text(int i) { return word[i] && strcmp(word[i],"-") ? word[i] : NULL; }
static int number(int i) { return word[i] ? (int)strtol(word[i],NULL,0) : 0; }

static void addresses(void)
{
    struct addrinfo h={0},*list=NULL;
    h.ai_family=number(3);
    h.ai_socktype=number(4);
    h.ai_protocol=number(5);
    h.ai_flags=number(6);
    int rc=getaddrinfo(text(1),text(2),&h,&list);
    printf("%d",rc);
    if (rc) return;
    for (struct addrinfo *p=list;p;p=p->ai_next) {
        char ip[64],port[8];
        if (getnameinfo(p->ai_addr,p->ai_addrlen,ip,sizeof ip,port,sizeof port,NI_NUMERICHOST|NI_NUMERICSERV)) exit(1);
        printf(" %s/%s/%d/%d",ip,port,p->ai_socktype,p->ai_protocol);
    }
    if (h.ai_flags & AI_CANONNAME) printf(" %s",list->ai_canonname);
    freeaddrinfo(list);
}

static void reverse(void)
{
    struct sockaddr_in6 a6={.sin6_family=AF_INET6};
    struct sockaddr_in a4={.sin_family=AF_INET};
    struct sockaddr *a=(void *)&a4;
    socklen_t n=sizeof a4;
    if (inet_pton(AF_INET,word[1],&a4.sin_addr)!=1) {
        if (inet_pton(AF_INET6,word[1],&a6.sin6_addr)!=1) exit(2);
        a6.sin6_scope_id=number(3);
        a=(void *)&a6;
        n=sizeof a6;
    }
    char name[1025]="-";
    int rc=getnameinfo(a,n,name,sizeof name,NULL,0,number(2));
    printf("%d %s",rc,rc?"-":name);
}

static void host(struct hostent *h)
{
    if (!h) { printf("null %d",h_errno); return; }
    printf("%s %d/%d",h->h_name,h->h_addrtype,h->h_length);
    for (char **p=h->h_aliases;*p;p++) printf(" %s",*p);
    char ip[64];
    for (char **p=h->h_addr_list;*p;p++) printf(" %s",inet_ntop(h->h_addrtype,*p,ip,sizeof ip));
}

static void service(struct servent *s)
{
    if (!s) { printf("null"); return; }
    printf("%s %d/%s",s->s_name,ntohs(s->s_port),s->s_proto);
    for (char **p=s->s_aliases;*p;p++) printf(" %s",*p);
}

static void query(void)
{
    const char *op=word[0];
    if (!strcmp(op,"gai")) addresses();
    else if (!strcmp(op,"gni")) reverse();
    else if (!strcmp(op,"host")) host(gethostbyname2(word[1],number(2)));
    else if (!strcmp(op,"addr")) {
        char ip[16];
        int family=strchr(word[1],':') ? AF_INET6 : AF_INET;
        if (inet_pton(family,word[1],ip)!=1) exit(3);
        host(gethostbyaddr(ip,family==AF_INET?4:16,family));
    } else if (!strcmp(op,"serv")) service(getservbyname(word[1],text(2)));
    else if (!strcmp(op,"port")) service(getservbyport(htons(number(1)),text(2)));
    else if (!strcmp(op,"hosts")) {
        /* Two rewound passes and a stopped one have to agree. */
        struct hostent *h;
        for (int i=0;i<3;i++) {
            sethostent(i);
            while ((h=gethostent())) { host(h); printf("; "); if (i==1) break; }
        }
        endhostent();
    } else if (!strcmp(op,"servs")) {
        struct servent *s;
        for (int i=0;i<3;i++) {
            setservent(i);
            while ((s=getservent())) { service(s); printf("; "); if (i==1) break; }
        }
        endservent();
    } else if (!strcmp(op,"net")) {
        struct netent *n=getnetbyaddr(strtoul(word[1],NULL,0),number(2));
        if (n) printf("%s %x",n->n_name,n->n_net); else printf("null");
    } else if (!strcmp(op,"links")) {
        struct if_nameindex *list=if_nameindex();
        if (!list) { printf("null"); return; }
        for (struct if_nameindex *p=list;p->if_index;p++) printf("%u:%s ",p->if_index,p->if_name);
        if_freenameindex(list);
    } else exit(4);
}

int main(int argc, char **argv)
{
    for (int i=1;i<argc;i++) {
        int n=0;
        memset(word,0,sizeof word);
        for (char *p=strtok(argv[i]," ");p && n<7;p=strtok(NULL," ")) word[n++]=p;
        if (n) query();
        puts("");
    }
    return 0;
}
