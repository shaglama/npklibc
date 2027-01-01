#include "events.h"

extern _Thread_local int amount;
extern int base(void);
extern int *value(void);
static _Thread_local int n=1;
static _Thread_local int empty;
int *visit(void)
{
    if (n++!=1 || empty++ || base()!=40 || amount!=24 || &amount!=value()) return NULL;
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
