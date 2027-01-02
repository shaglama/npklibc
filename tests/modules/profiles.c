#include <dlfcn.h>

_Static_assert(sizeof(&dlopen)==8 && sizeof(&dlsym)==8 && sizeof(&dlclose)==8 && sizeof(&dlerror)==8, "modules");
_Static_assert(RTLD_NOW==2 && RTLD_LAZY==1 && RTLD_GLOBAL==256 && RTLD_LOCAL==0, "binding");
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE)
_Static_assert(RTLD_NOLOAD==4 && RTLD_NODELETE==4096, "loader flags");
#elif defined(RTLD_NOLOAD) || defined(RTLD_NODELETE)
#error loader flags leaked
#endif
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE) || _POSIX_C_SOURCE >= 202405L
_Static_assert(sizeof(RTLD_DEFAULT)==8 && sizeof(RTLD_NEXT)==8, "special handles");
#elif defined(RTLD_DEFAULT) || defined(RTLD_NEXT)
#error special handles leaked
#endif
