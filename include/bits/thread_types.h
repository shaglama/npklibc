#ifndef NPKLIBC_BITS_THREAD_TYPES_H
#define NPKLIBC_BITS_THREAD_TYPES_H
typedef unsigned long __npk_thread_t;
typedef unsigned int __npk_key_t;
typedef int __npk_once_t;
typedef struct __npk_mutex {
    unsigned long __state;
    int __kind, __depth;
    unsigned long __prev, __next;
    int __error;
} __npk_mutex_t;
typedef struct __npk_cond { unsigned long __data[4]; } __npk_cond_t;
#endif
