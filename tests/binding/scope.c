/* Breadth-first resolution, executable overrides and local bindings. */
#if defined(DEEP)
int choose(void) { return 10; }
#elif defined(DEEP_CALL)
extern int choose(void);
int deep(void) { return choose(); }
#elif defined(DEFS)
int offered(void) { return 3; }
__attribute__((visibility("protected"))) int stable(void) { return 4; }
#elif defined(LEFT)
extern int deep(void);
extern int offered(void);
extern int stable(void);
int public_call(void) { return offered(); }
int protected_call(void) { return stable(); }
int descend(void) { return deep(); }
#elif defined(RIGHT)
int choose(void) { return 20; }
#elif defined(UNVERSIONED)
extern int price(void);
int unversioned(void) { return price(); }
#else
extern int total(void);
extern int unversioned(void);
extern int public_call(void);
extern int protected_call(void);
extern int descend(void);
int offered(void) { return 5; }
int stable(void) { return 6; }
#ifdef OVERRIDE
int price(void) { return 9; }
#endif
int main(void)
{
#ifdef OVERRIDE
    if (total()!=909 || unversioned()!=9) return 43;
#else
    if (total()!=3142) return 41;
    if (unversioned()!=42) return 42;
#endif
    if (public_call()!=5 || protected_call()!=4) return 44;
    if (descend()!=20) return 45;
    return 0;
}
#endif
