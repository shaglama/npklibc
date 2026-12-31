/* Keep the definitions and external references in separate objects. */
#include <stdint.h>
#ifndef TLS_ALIGN
#define TLS_ALIGN 64
#endif

_Alignas(TLS_ALIGN) _Thread_local volatile unsigned char image[1031] =
    {0x73, [17]=0x91, [1030]=0xe3};
_Alignas(TLS_ALIGN) _Thread_local volatile unsigned char zeros[8197];

int fresh_image(void)
{
    if ((uintptr_t)image % TLS_ALIGN || (uintptr_t)zeros % TLS_ALIGN) return 0;
    for (int i=0; i<1031; i++) {
        int expected = i==0 ? 0x73 : i==17 ? 0x91 : i==1030 ? 0xe3 : 0;
        if (image[i] != expected) return 0;
    }
    for (int i=0; i<8197; i++) if (zeros[i]) return 0;
    return 1;
}
