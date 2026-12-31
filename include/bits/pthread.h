#ifndef NPKLIBC_BITS_PTHREAD_H
#define NPKLIBC_BITS_PTHREAD_H
typedef unsigned long pthread_t;
typedef unsigned int pthread_key_t;
typedef struct { unsigned long __data[5]; } pthread_attr_t;
#define PTHREAD_STACK_MIN 16384
#define PTHREAD_KEYS_MAX 1024
#define PTHREAD_DESTRUCTOR_ITERATIONS 4
#endif
