#define _GNU_SOURCE
#include <arpa/inet.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) _Exit(__LINE__); } while (0)

#ifdef NPK
static void *worker(void *v)
{
    struct in_addr a={htonl(0x7f000001)};
    CHECK(!strcmp(inet_ntoa(a),"127.0.0.1"));
    return v;
}
#endif

int main(void)
{
    struct in_addr addr;
    const char *valid[]={"127.1","0177.0.1","0x7f.0.0.1","0x7f000001","2130706433","127.0.0.1"};
    for (int i=0;i<6;i++) {
        CHECK(inet_aton(valid[i],&addr) && ntohl(addr.s_addr)==0x7f000001);
        CHECK(inet_addr(valid[i])==addr.s_addr && !strcmp(inet_ntoa(addr),"127.0.0.1"));
    }
    const char *bad[]={"","-1","08","0x","256.1","1.256.1","1.2.3.256","1.2.65536",
                       "1.16777216","4294967296","0x100000000","1.2.3.4.5","1.2..3","1.",NULL};
    for (int i=0;bad[i];i++) CHECK(!inet_aton(bad[i],&addr) && inet_addr(bad[i])==INADDR_NONE);
    const char *max[]={"4294967295","037777777777","255.0xffffff","255.255.65535","255.255.255.255"};
    for (int i=0;i<5;i++)
        CHECK(inet_aton(max[i],&addr) && addr.s_addr==INADDR_BROADCAST);
    CHECK(inet_network("012.0x10.33.255")==0x0a1021ff);
    unsigned nets[]={10,0xac10,0xc00002},hosts[]={0x234567,0xabcd,0xff};
    for (int i=0;i<3;i++) {
        addr=inet_makeaddr(nets[i],hosts[i]);
        CHECK(inet_netof(addr)==nets[i] && inet_lnaof(addr)==hosts[i]);
    }
#ifdef NPK
    CHECK(inet_network("127.1")==0x7f01 && inet_network("256")==INADDR_NONE);
    CHECK(!inet_aton("1.2.3.4 trailing",&addr));
    char *saved=inet_ntoa(addr);
    pthread_t t;
    CHECK(!pthread_create(&t,NULL,worker,NULL) && !pthread_join(t,NULL));
    CHECK(!strcmp(saved,"192.0.2.255"));
#endif
    return 0;
}
