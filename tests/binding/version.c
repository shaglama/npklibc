#ifdef NEW_ONLY
int price(void) { return 42; }
#else
int old_price(void) { return 31; }
int new_price(void) { return 42; }
__asm__(".symver old_price,price@COST_1");
__asm__(".symver new_price,price@@COST_2");
#endif
