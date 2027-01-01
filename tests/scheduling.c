#define _GNU_SOURCE
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <semaphore.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"scheduling line %d errno %d\n",__LINE__,errno); _Exit(1); } } while (0)
static sem_t hold;
static void *waiter(void *arg) {
    CHECK(!sem_wait(&hold));
    return arg;
}

int main(void) {
    struct sched_param p={0},other={0};
#ifdef MUSL
    /* The pinned musl distribution stubs process scheduler policy. */
    int policy;
    CHECK(!pthread_getschedparam(pthread_self(),&policy,&p));
#else
    int policy=sched_getscheduler(0);
    CHECK(policy>=0 && policy==sched_getscheduler(getpid()));
    CHECK(sched_get_priority_min(SCHED_FIFO)==1 && sched_get_priority_max(SCHED_FIFO)==99);
    CHECK(sched_get_priority_min(SCHED_RR)==1 && sched_get_priority_max(SCHED_RR)==99);
    CHECK(!sched_get_priority_max(SCHED_OTHER) && !sched_get_priority_min(SCHED_OTHER));
    CHECK(sched_get_priority_min(-1)<0 && errno==EINVAL);
    CHECK(!sched_getparam(0,&p));
    CHECK(!sched_setscheduler(0,policy,&p) && !sched_setparam(0,&p));
    struct timespec interval;
    CHECK(!sched_rr_get_interval(0,&interval) && interval.tv_nsec>=0 && interval.tv_nsec<1000000000);
    other.sched_priority=-1;
    CHECK(sched_setparam(0,&other)<0 && errno==EINVAL);
#endif
    cpu_set_t all,check,one;
    memset(&all,255,sizeof all);
    CHECK(!sched_getaffinity(0,sizeof all,&all));
    CHECK(CPU_COUNT(&all)>0 && !sched_setaffinity(0,sizeof all,&all));
    int cpu=0;
    while (cpu<CPU_SETSIZE && !CPU_ISSET(cpu,&all)) cpu++;
    CHECK(cpu<CPU_SETSIZE);
    CPU_ZERO(&one);
    CPU_SET(cpu,&one);
    CPU_AND(&check,&all,&one);
    CHECK(CPU_COUNT(&one)==1 && CPU_EQUAL(&check,&one));
    CPU_XOR(&check,&check,&one);
    CHECK(!CPU_COUNT(&check));
    CPU_OR(&check,&one,&all);
    CHECK(CPU_EQUAL(&check,&all));
    CPU_CLR(cpu,&one);
    CHECK(!CPU_COUNT(&one));
    CPU_SET(cpu,&one);
    pthread_t thread;
    CHECK(!sem_init(&hold,0,0) && !pthread_create(&thread,NULL,waiter,NULL));
    int pol=-1;
    CHECK(!pthread_getschedparam(thread,&pol,&other) && pol==policy && other.sched_priority==p.sched_priority);
    CHECK(!pthread_setschedparam(thread,pol,&other));
    CHECK(!pthread_setschedprio(thread,p.sched_priority));
    CHECK(!pthread_setaffinity_np(thread,sizeof one,&one));
    CHECK(!pthread_getaffinity_np(thread,sizeof check,&check) && CPU_EQUAL(&check,&one));
    CHECK(!sched_getaffinity(0,sizeof check,&check) && CPU_EQUAL(&check,&all));
    CHECK(!sem_post(&hold) && !pthread_join(thread,NULL) && !sem_destroy(&hold));
#ifdef NPK
    errno=EDOM;
    CHECK(pthread_getschedparam(thread,&pol,&p)==ESRCH && errno==EDOM);
    CHECK(pthread_setschedprio(pthread_self(),-1)==EINVAL && errno==EDOM);
    CHECK(sched_getaffinity(0,1,&all)<0 && errno==EINVAL);
    CHECK(sysconf(_SC_PRIORITY_SCHEDULING)>0);
#endif
    puts("scheduler 1..99 thread affinity isolated");
    return 0;
}
