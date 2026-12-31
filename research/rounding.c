/* Compare optimized callers with and without dynamic rounding enabled. */
#include <fenv.h>
#include <math.h>
int main(void) {
    if (fesetround(FE_DOWNWARD)) return 2;
    if (nearbyint(1.5) != 1.0) return 1;
    return 0;
}
