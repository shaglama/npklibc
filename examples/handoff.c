/* Share one page between a producer and a line counter. The queue
   carries lengths. A posted semaphore returns the page to the producer. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <mqueue.h>
#include <semaphore.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

struct page {
    unsigned long lines, bytes;
    char data[4080];
};

static int count(struct page *p, mqd_t queue, sem_t *available)
{
    for (;;) {
        size_t n;
        ssize_t got;
        do {
            got = mq_receive(queue, (char *)&n, sizeof n, NULL);
        } while (got < 0 && errno == EINTR);
        if (got != (ssize_t)sizeof n || n > sizeof p->data) return 1;
        if (!n) return 0;
        for (size_t i = 0; i < n; i++) p->lines += p->data[i] == '\n';
        p->bytes += n;
        if (sem_post(available)) return 1;
    }
}

static int produce(struct page *p, mqd_t queue, sem_t *available)
{
    for (;;) {
        struct timespec limit;
        if (clock_gettime(CLOCK_REALTIME, &limit)) return 1;
        limit.tv_sec += 10;
        while (sem_timedwait(available, &limit))
            if (errno != EINTR) return 1;
        ssize_t got;
        do {
            got = read(STDIN_FILENO, p->data, sizeof p->data);
        } while (got < 0 && errno == EINTR);
        size_t n = got > 0 ? (size_t)got : 0;
        while (mq_send(queue, (const char *)&n, sizeof n, 0))
            if (errno != EINTR) return 1;
        if (!n) return got < 0;
    }
}

int main(void)
{
    /* Unlink each name immediately. The handles survive across fork. */
    char name[64];
    snprintf(name, sizeof name, "/npk-page-%ld", (long)getpid());
    int file = shm_open(name, O_CREAT|O_EXCL|O_RDWR, 0600);
    if (file < 0 || shm_unlink(name) || ftruncate(file, sizeof(struct page))) return 1;
    struct page *p = mmap(NULL, sizeof *p, PROT_READ|PROT_WRITE, MAP_SHARED, file, 0);
    if (p == MAP_FAILED || close(file)) return 1;

    snprintf(name, sizeof name, "/npk-ready-%ld", (long)getpid());
    sem_t *available = sem_open(name, O_CREAT|O_EXCL, 0600, 1u);
    if (available == SEM_FAILED || sem_unlink(name)) return 1;

    struct mq_attr attr = {0};
    attr.mq_maxmsg = 1;
    attr.mq_msgsize = sizeof(size_t);
    snprintf(name, sizeof name, "/npk-size-%ld", (long)getpid());
    mqd_t queue = mq_open(name, O_CREAT|O_EXCL|O_RDWR, 0600, &attr);
    if (queue == (mqd_t)-1 || mq_unlink(name)) return 1;

    pid_t child = fork();
    if (child < 0) return 1;
    if (!child) _Exit(count(p, queue, available));

    int error = produce(p, queue, available);
    if (error) kill(child, SIGTERM);
    int status;
    while (waitpid(child, &status, 0) < 0)
        if (errno != EINTR) return 1;
    if (!error && !status) printf("%lu lines, %lu bytes\n", p->lines, p->bytes);
    if (mq_close(queue) || sem_close(available) || munmap(p, sizeof *p)) return 1;
    return error || status;
}
