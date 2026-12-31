/* Resolve a TCP endpoint, or look up the name of a numeric address. */
#define _POSIX_C_SOURCE 200809L
#include <netdb.h>
#include <stdio.h>
#include <string.h>

int main(int argc,char **argv)
{
    if (argc!=4) {
        fprintf(stderr,"usage: resolve 4|6|any|reverse host service\n");
        return 1;
    }
    struct addrinfo hints={0},*list=NULL;
    hints.ai_socktype=SOCK_STREAM;
    hints.ai_flags=AI_CANONNAME;
    int reverse=!strcmp(argv[1],"reverse");
    if (reverse) hints.ai_flags=AI_NUMERICHOST|AI_NUMERICSERV;
    else if (!strcmp(argv[1],"4")) hints.ai_family=AF_INET;
    else if (!strcmp(argv[1],"6")) hints.ai_family=AF_INET6;
    else if (strcmp(argv[1],"any")) return 1;
    int rc=getaddrinfo(argv[2],argv[3],&hints,&list);
    if (!rc) {
        for (struct addrinfo *p=list;p;p=p->ai_next) {
            char host[1025],port[256];
            int flags=reverse ? NI_NAMEREQD : NI_NUMERICHOST|NI_NUMERICSERV;
            rc=getnameinfo(p->ai_addr,p->ai_addrlen,host,sizeof host,port,sizeof port,flags);
            if (rc) break;
            const char *name=list->ai_canonname;
            if (printf("%s %s %s\n",host,port,name?name:"-")<0) { rc=EAI_SYSTEM; break; }
        }
        freeaddrinfo(list);
    }
    if (rc) fprintf(stderr,"%d %s\n",rc,gai_strerror(rc));
    return rc ? 2 : 0;
}
