#ifndef NPKLIBC_THREADS_H
#define NPKLIBC_THREADS_H
#include <bits/features.h>
#include <bits/thread_types.h>
#include <time.h>
__NPK_BEGIN

typedef __npk_thread_t thrd_t;
typedef __npk_key_t tss_t;
typedef __npk_mutex_t mtx_t;
typedef __npk_cond_t cnd_t;
#include <bits/once.h>
typedef int (*thrd_start_t)(void *);
typedef void (*tss_dtor_t)(void *);

#define TSS_DTOR_ITERATIONS 4
#if !defined(__cplusplus) && (!defined(__STDC_VERSION__) || __STDC_VERSION__ <= 201710L)
#define thread_local _Thread_local
#endif
enum { thrd_success, thrd_busy, thrd_error, thrd_nomem, thrd_timedout };
enum { mtx_plain=0, mtx_recursive=1, mtx_timed=2 };

int thrd_create(thrd_t *, thrd_start_t, void *);
thrd_t thrd_current(void);
int thrd_equal(thrd_t, thrd_t);
__NPK_NORETURN void thrd_exit(int);
int thrd_join(thrd_t, int *);
int thrd_detach(thrd_t);
int thrd_sleep(const struct timespec *, struct timespec *);
void thrd_yield(void);
int tss_create(tss_t *, tss_dtor_t);
void tss_delete(tss_t);
void *tss_get(tss_t);
int tss_set(tss_t, void *);

int mtx_init(mtx_t *, int);
void mtx_destroy(mtx_t *);
int mtx_lock(mtx_t *);
int mtx_trylock(mtx_t *);
int mtx_timedlock(mtx_t *__restrict, const struct timespec *__restrict);
int mtx_unlock(mtx_t *);
int cnd_init(cnd_t *);
void cnd_destroy(cnd_t *);
int cnd_wait(cnd_t *, mtx_t *);
int cnd_timedwait(cnd_t *__restrict, mtx_t *__restrict, const struct timespec *__restrict);
int cnd_signal(cnd_t *);
int cnd_broadcast(cnd_t *);
__NPK_END
#endif
