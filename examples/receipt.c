#include <stdio.h>
extern int price(const char *);
int main(void)
{
    int total=3*price("pencil")+2*price("notebook");
    printf("5 items, $%d.%02d\n",total/100,total%100);
    return total!=800;
}
