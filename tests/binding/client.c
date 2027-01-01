extern int first(void);
extern int price(void);
__asm__(".symver first,price@COST_1");
int total(void) { return first()*100 + price(); }
