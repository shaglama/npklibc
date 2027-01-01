/* Time a named lock in the uncontended case, a queue round trip and
   the full submit-to-result path for a resident 4 KiB file read. */
#define _GNU_SOURCE
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <mqueue.h>
#include <semaphore.h>
#include <signal.h>
#include <string.h>
#include <unistd.h>
#include "timer.h"
#undef NPK_BENCH_CLOCK_ID
#define NPK_BENCH_CLOCK_ID 3L
#define now cpu_now
#include "timer.h"
#undef now

int main(int argc, char **argv)
{
    if (argc != 2) return 1;
    unsigned long times[3];
    sem_t *s = sem_open(argv[1], O_CREAT|O_EXCL, 0600, 1u);
    if (s == SEM_FAILED || sem_unlink(argv[1])) return 2;
    unsigned long start = cpu_now();
    for (int i = 0; i < 200000; i++)
        if (sem_wait(s) || sem_post(s)) return 3;
    times[0] = cpu_now() - start;
    if (sem_close(s)) return 4;

    struct mq_attr settings = {0};
    settings.mq_maxmsg = 2;
    settings.mq_msgsize = 32;
    mqd_t q = mq_open(argv[1], O_RDWR|O_CREAT|O_EXCL, 0600, &settings);
    if (q == (mqd_t)-1 || mq_unlink(argv[1])) return 5;
    char input[4096], output[4096];
    memset(input, 42, sizeof input);
    start = cpu_now();
    for (int i = 0; i < 10000; i++) {
        unsigned priority;
        if (mq_send(q, input, 32, 7) || mq_receive(q, output, 32, &priority) != 32 ||
            priority != 7 || memcmp(input, output, 32)) return 6;
    }
    times[1] = cpu_now() - start;
    if (mq_close(q)) return 7;

    int file = open("data", O_RDWR|O_CREAT|O_EXCL, 0600);
    if (file < 0 || unlink("data") || write(file, input, sizeof input) != 4096) return 8;
    struct aiocb job = {0};
    job.aio_fildes = file;
    job.aio_buf = output;
    job.aio_nbytes = sizeof output;
    job.aio_sigevent.sigev_notify = SIGEV_NONE;
    const struct aiocb *list[] = {&job};
    start = now();
    for (int i = 0; i < 1000; i++) {
        if (aio_read(&job)) return 9;
        while (aio_error(&job) == EINPROGRESS)
            if (aio_suspend(list, 1, NULL)) return 10;
        if (aio_return(&job) != 4096) return 11;
    }
    times[2] = now() - start;
    if (close(file) || memcmp(input, output, 4096)) return 12;
    return write(1, times, sizeof times) != sizeof times;
}
