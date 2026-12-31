/* The runner supplies COUNT. GNU range initializers keep the corpus small. */
static int anchor;
static _Thread_local int *volatile local=&anchor;
#if COUNT
static int *volatile slots[COUNT]={[0 ... COUNT-1]=&anchor};
#endif

__attribute__((constructor)) static void start(void)
{
    if (local==&anchor) ++*local;
}

int main(void)
{
    if (anchor!=1) return 1;
#if COUNT
    for (int i=0;i<COUNT;i++) if (slots[i]!=&anchor) return 2;
#endif
    return 0;
}
