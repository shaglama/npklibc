/* Report how each loader binds the same old, default and plain requests. */
#include <stdio.h>

extern int total(void);
extern int unversioned(void);
#ifdef OVERRIDE
int price(void) { return 9; }
#endif

int main(void)
{
    int pair=total();
    printf("%d,%d,%d\n",pair/100,pair%100,unversioned());
    return 0;
}
