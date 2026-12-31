#define _GNU_SOURCE
#include <errno.h>
#include <float.h>
#include <fenv.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)
static char text[20000];

int main(void) {
    int n=0;
    double d;
    float f;
    long double l;
    char c;
    CHECK(sscanf("-1.25 3e2 0xa.bp-1!", "%f %lf %La%n%c", &f,&d,&l,&n,&c)==4);
    CHECK(f==-1.25f && d==300 && l==5.34375L && n==18 && c=='!');
    CHECK(sscanf("12.5+3e+2!", "%*4f%5lf%c",&d,&c)==2 && d==300 && c=='!');
    CHECK(sscanf("inF NaN -INFINITY", "%g %lE %LA",&f,&d,&l)==3);
    CHECK(isinf(f) && isnan(d) && isinf(l) && signbit(l));
    CHECK(sscanf("x", "%lf",&d)==0 && sscanf("  ", "%f",&f)==EOF);
    CHECK(snprintf(text,sizeof text,"%+#012.2A",1.625)==12 && !strcmp(text,"+0X001.A0P+0"));
    CHECK(snprintf(text,sizeof text,"%.0a",1.5)>0 && strtod(text,NULL)==2);
    CHECK(sscanf("12.345", "%4lf%n%c",&d,&n,&c)==2 && d==12.3 && n==4 && c=='4');
    int pipefd[2];
    CHECK(!pipe(pipefd));
    FILE *file=fdopen(pipefd[0],"r");
    CHECK(file && write(pipefd[1],"0x1.8p2!5.25;",13)==13);
    CHECK(fscanf(file,"%la",&d)==1 && d==6 && getc(file)=='!');
    CHECK(fscanf(file,"%Lf",&l)==1 && l==5.25L && getc(file)==';');
    CHECK(!close(pipefd[1]) && !fclose(file));
    char *s=NULL;
    CHECK(asprintf(&s,"%+.2f/%.3Le",1.25,-2.0L)==16 && !strcmp(s,"+1.25/-2.000e+00"));
    free(s);
    n=snprintf(text,sizeof text,"%d %.2f %Lf %d %.1f%.1f%.1f%.1f%.1f%.1f%.1f%.1f%.1f %La",
               7,1.25,2.0L,9,3.,4.,5.,6.,7.,8.,9.,10.,11.,1.125L);
    CHECK(n>0 && strstr(text,"7 1.25 2.000000 9 3.04.05.06.07.08.09.010.011.0 "));
    CHECK(sscanf(strrchr(text,' '),"%La",&l)==1 && l==1.125L);
    const double values[]={0.0,-0.0,0.5,-1.5,2.5,0.1,-3.141592653589793,1e-4,
        0.00009999999,9.99999,1234567.875,0x1.fffffffffffffp0,DBL_MIN,DBL_TRUE_MIN,
        -DBL_MAX,INFINITY,-INFINITY,NAN};
    for (size_t i=0;i<sizeof values/sizeof *values;i++) {
        double x=values[i];
        n=snprintf(text,sizeof text,"%+.3f|%#.0e|% 15.6G|%#-14.7g|%012.4E|%.17g",x,x,x,x,x,x);
        CHECK(n>0 && n<(int)sizeof text && puts(text)>=0);
        CHECK(snprintf(text,sizeof text,"%a",x)>0 && sscanf(text,"%la",&d)==1);
        CHECK((isnan(x) && isnan(d)) || (x==d && !!signbit(d)==!!signbit(x)));
        if (!isfinite(x)) continue;
        CHECK(snprintf(text,sizeof text,"%.17g",x)>0 && strtod(text,NULL)==x);
        for (int cut=0;cut<25;cut++) {
            char buf[26];
            memset(buf,'?',sizeof buf);
            int wrote=snprintf(buf,cut,"%+015.8f",x);
            CHECK(wrote>=15 && buf[cut]=='?' && (!cut || buf[cut>wrote?wrote:cut-1]==0));
        }
    }
    const long double wide[]={1.0L+LDBL_EPSILON,-LDBL_MIN,LDBL_TRUE_MIN,LDBL_MAX};
    for (int i=0;i<4;i++) {
        CHECK(snprintf(text,sizeof text,"%.21Lg",wide[i])>0 && puts(text)>=0);
        CHECK(sscanf(text,"%Lf",&l)==1 && l==wide[i]);
        CHECK(snprintf(text,sizeof text,"%La",wide[i])>0 && strtold(text,NULL)==wide[i]);
    }
    int modes[]={FE_TONEAREST,FE_TOWARDZERO,FE_UPWARD,FE_DOWNWARD};
    for (int i=0;i<4;i++) {
        CHECK(!fesetround(modes[i]));
        CHECK(printf("%.0f %.0f %.1f %.2e %.3g %.1Lf\n",2.5,-1.5,0.25,-9.125,1234.5,-1.75L)>0);
    }
    CHECK(!fesetround(FE_TONEAREST));
    for (int i=2047;i<=2049;i++) {
        CHECK(snprintf(text,sizeof text,"%.*f",i,0.125)==i+2 && puts(text)>=0);
    }
    return fflush(stdout);
}
