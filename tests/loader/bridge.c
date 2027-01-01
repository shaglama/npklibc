extern int amount;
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
int *shared_slot(void) { return slot(); }
void change_const(void) { sealed=0; }
