#ifndef NPKLIBC_STDATOMIC_H
#define NPKLIBC_STDATOMIC_H
#include <bits/features.h>
#ifdef __cplusplus
#error <stdatomic.h> needs C. C++ programs use <atomic> or the __atomic built-ins
#endif
#if __NPK_C23
#define __STDC_VERSION_STDATOMIC_H__ 202311L
#define ATOMIC_CHAR8_T_LOCK_FREE 2
#endif

/* The x86-64 target has native aligned atomics through eight bytes. */
#define ATOMIC_BOOL_LOCK_FREE 2
#define ATOMIC_CHAR_LOCK_FREE 2
#define ATOMIC_CHAR16_T_LOCK_FREE 2
#define ATOMIC_CHAR32_T_LOCK_FREE 2
#define ATOMIC_WCHAR_T_LOCK_FREE 2
#define ATOMIC_SHORT_LOCK_FREE 2
#define ATOMIC_INT_LOCK_FREE 2
#define ATOMIC_LONG_LOCK_FREE 2
#define ATOMIC_LLONG_LOCK_FREE 2
#define ATOMIC_POINTER_LOCK_FREE 2
typedef enum memory_order {
    memory_order_relaxed=__ATOMIC_RELAXED,
    memory_order_consume=__ATOMIC_CONSUME,
    memory_order_acquire=__ATOMIC_ACQUIRE,
    memory_order_release=__ATOMIC_RELEASE,
    memory_order_acq_rel=__ATOMIC_ACQ_REL,
    memory_order_seq_cst=__ATOMIC_SEQ_CST
} memory_order;

typedef _Atomic(_Bool) atomic_bool;
typedef _Atomic(char) atomic_char;
typedef _Atomic(signed char) atomic_schar;
typedef _Atomic(unsigned char) atomic_uchar;
typedef _Atomic(short) atomic_short;
typedef _Atomic(unsigned short) atomic_ushort;
typedef _Atomic(int) atomic_int;
typedef _Atomic(unsigned int) atomic_uint;
typedef _Atomic(long) atomic_long;
typedef _Atomic(unsigned long) atomic_ulong;
typedef _Atomic(long long) atomic_llong;
typedef _Atomic(unsigned long long) atomic_ullong;
#if __NPK_C23
typedef _Atomic(unsigned char) atomic_char8_t;
#endif
typedef _Atomic(unsigned short) atomic_char16_t;
typedef _Atomic(unsigned int) atomic_char32_t;
typedef _Atomic(__WCHAR_TYPE__) atomic_wchar_t;
typedef _Atomic(signed char) atomic_int_least8_t;
typedef _Atomic(unsigned char) atomic_uint_least8_t;
typedef _Atomic(short) atomic_int_least16_t;
typedef _Atomic(unsigned short) atomic_uint_least16_t;
typedef _Atomic(int) atomic_int_least32_t;
typedef _Atomic(unsigned int) atomic_uint_least32_t;
typedef _Atomic(long) atomic_int_least64_t;
typedef _Atomic(unsigned long) atomic_uint_least64_t;
typedef _Atomic(signed char) atomic_int_fast8_t;
typedef _Atomic(unsigned char) atomic_uint_fast8_t;
typedef _Atomic(short) atomic_int_fast16_t;
typedef _Atomic(unsigned short) atomic_uint_fast16_t;
typedef _Atomic(int) atomic_int_fast32_t;
typedef _Atomic(unsigned int) atomic_uint_fast32_t;
typedef _Atomic(long) atomic_int_fast64_t;
typedef _Atomic(unsigned long) atomic_uint_fast64_t;
typedef _Atomic(long) atomic_intptr_t;
typedef _Atomic(unsigned long) atomic_uintptr_t;
typedef _Atomic(__SIZE_TYPE__) atomic_size_t;
typedef _Atomic(__PTRDIFF_TYPE__) atomic_ptrdiff_t;
typedef _Atomic(long) atomic_intmax_t;
typedef _Atomic(unsigned long) atomic_uintmax_t;
typedef struct { atomic_bool __set; } atomic_flag;
/* These six functions may also be called through their addresses. */
void atomic_thread_fence(memory_order);
void atomic_signal_fence(memory_order);
_Bool atomic_flag_test_and_set(volatile atomic_flag *);
_Bool atomic_flag_test_and_set_explicit(volatile atomic_flag *, memory_order);
void atomic_flag_clear(volatile atomic_flag *);
void atomic_flag_clear_explicit(volatile atomic_flag *, memory_order);

#define ATOMIC_FLAG_INIT {0}
#if !__NPK_C23
#define ATOMIC_VAR_INIT(v) (v)
#endif
#define kill_dependency(v) (v)
#define atomic_thread_fence(o) __atomic_thread_fence(o)
#define atomic_signal_fence(o) __atomic_signal_fence(o)
#define atomic_is_lock_free(p) __atomic_is_lock_free(sizeof(*(p)),(p))

#ifdef __clang__
#define atomic_init(p,v) __c11_atomic_init(p,v)
#define atomic_load_explicit __c11_atomic_load
#define atomic_store_explicit __c11_atomic_store
#define atomic_exchange_explicit __c11_atomic_exchange
#define atomic_compare_exchange_strong_explicit __c11_atomic_compare_exchange_strong
#define atomic_compare_exchange_weak_explicit __c11_atomic_compare_exchange_weak
#define atomic_fetch_add_explicit __c11_atomic_fetch_add
#define atomic_fetch_sub_explicit __c11_atomic_fetch_sub
#define atomic_fetch_or_explicit __c11_atomic_fetch_or
#define atomic_fetch_xor_explicit __c11_atomic_fetch_xor
#define atomic_fetch_and_explicit __c11_atomic_fetch_and
#else
/* Capture the address once. Lvalue conversion removes the qualifier
   while retaining the actual value type, including aggregates. */
#define __NPK_VALUE(p) __typeof__((void)0,*(p))
#define atomic_init(p,v) atomic_store_explicit(p,v,memory_order_relaxed)
#define atomic_load_explicit(p,o) __extension__ ({ \
    __auto_type __np = (p); __NPK_VALUE(__np) __out; \
    __atomic_load(__np,&__out,(o)); __out; })
#define atomic_store_explicit(p,v,o) __extension__ ({ \
    __auto_type __np = (p); __NPK_VALUE(__np) __in = (v); \
    __atomic_store(__np,&__in,(o)); })
#define atomic_exchange_explicit(p,v,o) __extension__ ({ \
    __auto_type __np = (p); __NPK_VALUE(__np) __in = (v), __out; \
    __atomic_exchange(__np,&__in,&__out,(o)); __out; })
#define __NPK_COMPARE(p,e,v,w,s,f) __extension__ ({ \
    __auto_type __np = (p); __NPK_VALUE(__np) __in = (v); \
    __atomic_compare_exchange(__np,(e),&__in,w,(s),(f)); })
#define atomic_compare_exchange_strong_explicit(p,e,v,s,f) __NPK_COMPARE(p,e,v,0,s,f)
#define atomic_compare_exchange_weak_explicit(p,e,v,s,f) __NPK_COMPARE(p,e,v,1,s,f)
/* GNU pointer increments use bytes. The C interface takes elements. */
#define __NPK_STEP(p) sizeof(*__builtin_choose_expr(__builtin_classify_type(*(p))==5,*(p),(char *)0))
#define atomic_fetch_add_explicit(p,v,o) __atomic_fetch_add((p),(v)*__NPK_STEP(p),(o))
#define atomic_fetch_sub_explicit(p,v,o) __atomic_fetch_sub((p),(v)*__NPK_STEP(p),(o))
#define atomic_fetch_or_explicit(p,v,o) __atomic_fetch_or((p),(v),(o))
#define atomic_fetch_xor_explicit(p,v,o) __atomic_fetch_xor((p),(v),(o))
#define atomic_fetch_and_explicit(p,v,o) __atomic_fetch_and((p),(v),(o))
#endif

#define atomic_flag_test_and_set_explicit(p,o) atomic_exchange_explicit(&(p)->__set,1,o)
#define atomic_flag_clear_explicit(p,o) atomic_store_explicit(&(p)->__set,0,o)
#define atomic_load(p) atomic_load_explicit(p,memory_order_seq_cst)
#define atomic_store(p,v) atomic_store_explicit(p,v,memory_order_seq_cst)
#define atomic_exchange(p,v) atomic_exchange_explicit(p,v,memory_order_seq_cst)
#define atomic_compare_exchange_strong(p,e,v) \
    atomic_compare_exchange_strong_explicit(p,e,v,memory_order_seq_cst,memory_order_seq_cst)
#define atomic_compare_exchange_weak(p,e,v) \
    atomic_compare_exchange_weak_explicit(p,e,v,memory_order_seq_cst,memory_order_seq_cst)
#define atomic_fetch_add(p,v) atomic_fetch_add_explicit(p,v,memory_order_seq_cst)
#define atomic_fetch_sub(p,v) atomic_fetch_sub_explicit(p,v,memory_order_seq_cst)
#define atomic_fetch_or(p,v) atomic_fetch_or_explicit(p,v,memory_order_seq_cst)
#define atomic_fetch_xor(p,v) atomic_fetch_xor_explicit(p,v,memory_order_seq_cst)
#define atomic_fetch_and(p,v) atomic_fetch_and_explicit(p,v,memory_order_seq_cst)
#define atomic_flag_test_and_set(p) atomic_flag_test_and_set_explicit(p,memory_order_seq_cst)
#define atomic_flag_clear(p) atomic_flag_clear_explicit(p,memory_order_seq_cst)
#endif
