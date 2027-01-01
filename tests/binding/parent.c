#include "events.h"

extern _Thread_local int amount;
extern int base(void);
extern int *value(void);
/* This DSO needs a module ID even though its whole TLS image is .tbss. */
static _Thread_local volatile int empty;
#ifdef NPK
extern _Thread_local int missing __attribute__((weak));
#endif
int *visit(void)
{
#ifdef NPK
    /* Keep the actual weak relocation observable even if the optimizer
       assumes the address of a thread-local object is non-null. */
    int *volatile absent=&missing;
    if (absent) return NULL;
#endif
    if (empty++ || base()!=40 || amount!=24 || &amount!=value()) return NULL;
    return &amount;
}
__attribute__((constructor)) static void ready(void)
{
    if (amount!=23) _Exit(65);
    mark('D');
#ifdef EARLY
    exit(27);
#endif
}
__attribute__((destructor)) static void done(void) { mark('d'); }
