/* Package 807 runnable cross-target ABI layout probe (compiled via clang --target=...). */
#if defined(PROBE_SCALARS)
const unsigned int abi_scalars[10] = {
    (unsigned int)sizeof(void *),
    (unsigned int)sizeof(long),
    (unsigned int)sizeof(long double),
    (unsigned int)__LDBL_MANT_DIG__,
    (unsigned int)_Alignof(long double),
    (unsigned int)sizeof(__builtin_va_list),
    (unsigned int)_Alignof(__builtin_va_list),
    (unsigned int)_Alignof(long long),
    (unsigned int)(((char)-1) > 0 ? 1u : 0u),
    (unsigned int)sizeof(long long),
};
#elif defined(PROBE_HEADERS)
#include <stdint.h>
#include <stddef.h>
#include <limits.h>
#include <time.h>
#include <sys/stat.h>
#include <setjmp.h>

const unsigned int abi_headers[8] = {
    (unsigned int)sizeof(int64_t),
    (unsigned int)sizeof(intptr_t),
    (unsigned int)sizeof(size_t),
    (unsigned int)sizeof(time_t),
    (unsigned int)sizeof(struct stat),
    (unsigned int)sizeof(jmp_buf),
    (unsigned int)(CHAR_MIN < 0 ? 1u : 0u),
    (unsigned int)(((char)-1) < 0 ? 1u : 0u),
};
#else
#error "define PROBE_SCALARS or PROBE_HEADERS"
#endif
