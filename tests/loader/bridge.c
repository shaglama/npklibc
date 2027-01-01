extern int amount;
extern _Thread_local int visible __attribute__((tls_model("initial-exec")));
extern int leaf(void);
extern int *slot(void);
static int *volatile exported=&amount;
static int (*volatile call_leaf)(void)=leaf;
static int (*volatile sealed)(void) __attribute__((section(".data.rel.ro")))=leaf;

int bridge(void)
{
    if (exported!=&amount || call_leaf!=leaf || *slot()!=19) return -1;
    return sealed();
}
int *shared_slot(void)
{
    int *p=slot();
    if (visible!=27 || ((unsigned long)&visible&63)) return 0;
    ++visible;
    return p;
}
void change_const(void) { sealed=0; }
