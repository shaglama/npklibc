#include <stdio.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <fenv.h>
#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)

int main(void) {
    uint64_t seed=526;
    char text[600];
    for (int i=0;i<2048;i++) {
        seed=seed*6364136223846793005UL+1442695040888963407UL;
        double d;
        memcpy(&d,&seed,sizeof d);
        if (!isfinite(d)) continue;
        float f;
        memcpy(&f,&seed,sizeof f);
        if (isfinite(f)) {
            CHECK(snprintf(text,sizeof text,"%.9g",f)>0);
            CHECK(strtof(text,NULL)==f);
        }
        CHECK(snprintf(text,sizeof text,"%.17g",d)>0);
        CHECK(strtod(text,NULL)==d);
        CHECK(snprintf(text,sizeof text,"%a",d)>0);
        double back;
        CHECK(sscanf(text,"%la",&back)==1 && back==d);
        int n=snprintf(text,sizeof text,"%#.*g|%+0*.*e|%.*f",i%20,d,26,i%17,d,i%12,d);
        CHECK(n>0 && n<(int)sizeof text && puts(text)>=0);
    }
    return fflush(stdout);
}
