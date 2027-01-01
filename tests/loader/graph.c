/* A -> B -> A is a real DT_NEEDED cycle. Both edges also reach the
   same counter via two names for one inode. */
#if defined(MISSING)
int leaf(void) { return 0; }
int *slot(void) { return 0; }
#elif defined(COUNTER)
static int n;
int tick(void) { return ++n; }
#elif defined(LEFT)
extern int right(void);
extern int tick(void);
int marker(void) { return 10; }
int left(void) { int first=tick(); return 100*first+right(); }
#elif defined(RIGHT)
extern int marker(void);
extern int tick(void);
int right(void) { return marker()+tick(); }
#else
extern int left(void);
int main(void) { return left()!=112; }
#endif
