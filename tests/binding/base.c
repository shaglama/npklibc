#include "events.h"

_Thread_local int amount=23;
static _Thread_local int local=17;
static _Thread_local int *volatile pointer;
static _Thread_local char space[32769] __attribute__((aligned(128)));
int base(void)
{
    if (pointer || local!=17 || space[32768] || ((unsigned long)space&127)) return -1;
    space[32768]=1;
    pointer=&amount;
    return (*pointer)++ + local++;
}
int *value(void) { return &amount; }

void boot(void) { mark('I'); }
void halt(void) { mark('i'); }
__attribute__((constructor(201))) static void before(void) { mark('A'); }
__attribute__((constructor(202))) static void after(void) { mark('B'); }
__attribute__((destructor(201))) static void first(void) { mark('a'); }
__attribute__((destructor(202))) static void second(void) { mark('b'); }
