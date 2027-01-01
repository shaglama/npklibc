#ifndef VALUE
#define VALUE 37
#endif
int amount=VALUE;
extern int optional(void) __attribute__((weak));
static int private_number=5;
static int *volatile self=&private_number;
static volatile unsigned char blanks[32769];
_Thread_local int visible __attribute__((aligned(64),tls_model("initial-exec")))=27;
static _Thread_local int local __attribute__((tls_model("initial-exec")))=19;
static _Thread_local int *volatile local_pointer __attribute__((tls_model("initial-exec")))=&private_number;
int *slot(void) { return &local; }
int leaf(void)
{
    if (optional || self!=&private_number || local_pointer!=&private_number || blanks[32768]) return -1;
    blanks[32768]=1;
    return *self+amount;
}
