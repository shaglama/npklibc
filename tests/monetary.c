/* strfmon limits and padding. CHECKs under __GLIBC__ also hold in glibc. */
#define _GNU_SOURCE
#include <errno.h>
#include <float.h>
#include <locale.h>
#include <monetary.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"monetary line %d\n",__LINE__); _Exit(1); } } while (0)

static char buf[1024];
static int gives(const char *format,double value,const char *expected)
{
    memset(buf,'!',sizeof buf);
    ssize_t n=strfmon(buf,sizeof buf,format,value);
    if (n!=(ssize_t)strlen(expected) || strcmp(buf,expected)) {
        fprintf(stderr,"%s: %zd [%.100s], not [%s]\n",format,n,n<0?"":buf,expected);
        return 0;
    }
    return 1;
}
static void shared(void)
{
    const char *const formats[]={"%n","%i","%12n","%!n","%.0n","%.3n","%^n","a%%b%n"};
    const double values[]={0,1,-1,0.005,123.45,-98765.4321,1e15,-0.001};
    for (size_t i=0;i<sizeof formats/sizeof *formats;i++) for (size_t j=0;j<sizeof values/sizeof *values;j++) {
        CHECK(strfmon(buf,sizeof buf,formats[i],values[j])>0);
        puts(buf);
    }
    /* No digit of a long number is lost. */
    char exact[400];
    const double big[]={1e60,1e200,DBL_MAX,-DBL_MAX};
    for (int i=0;i<4;i++) {
        sprintf(exact,"%.2f",big[i]);
        CHECK(gives("%n",big[i],exact));
    }
    sprintf(exact,"%.150f",1.1);
    CHECK(gives("%.150n",1.1,exact));
    errno=0;
    CHECK(strfmon(buf,4,"%n",12.34)==-1 && errno==E2BIG && strfmon(buf,6,"%n",12.34)==5);
    errno=0;
    CHECK(strfmon(buf,sizeof buf,"%2000000000n",1.0)==-1 && errno==E2BIG);
}
#if defined(__GLIBC__) || defined(NPK)
static void padding(void)
{
    CHECK(gives("%-10n|",12.5,"12.50     |") && gives("%-3n|",-12.5,"-12.50|"));
    CHECK(gives("%#5n",123.45,"   123.45") && gives("%#5n",-123.45,"-  123.45"));
    CHECK(gives("%=*#5n",-0.5,"-****0.50") && gives("%=0#3n",1234567.0," 1234567.00"));
    CHECK(gives("%(n",-3.5,"(3.50)") && gives("%(#4n",-3.5,"(   3.50)") && gives("%14#5.1n",-3.5,"      -    3.5"));
}
#endif
#ifdef NPK
static void limits(void)
{
    /* Each of these once trapped or took seconds. */
    const char *const huge[]={"%.2000000000n","%#2000000000n","%2147483647n","%99999999999999999999n","%#99999999999999999999n",
        "%.99999999999999999999n","%-2147483648n","%#9223372036854775807.9223372036854775807n"};
    for (size_t i=0;i<sizeof huge/sizeof *huge;i++) {
        errno=0;
        CHECK(strfmon(buf,sizeof buf,huge[i],1.0)==-1 && errno==E2BIG);
    }
    /* A positive value keeps the column of the closing parenthesis. */
    CHECK(gives("%(#5n|",123.45,"   123.45 |") && gives("%(#5n|",-123.45,"(  123.45)|") && gives("%(n|",1.0,"1.00|"));
    /* C has no signs for the + flag, and ( excludes it. */
    const char *const signs[]={"%+n","%+i","%-+12n","%+(n","%(+n"};
    for (size_t i=0;i<sizeof signs/sizeof *signs;i++) {
        errno=0;
        CHECK(strfmon(buf,sizeof buf,signs[i],1.0)==-1 && errno==EINVAL);
    }
    CHECK(setlocale(LC_ALL,"en_US.UTF-8"));
    CHECK(gives("%+n",-2.5,"-$2.50") && gives("%+#3i",2.5," USD   2.50") && gives("%+.0n",-0.2,"-$0"));
    errno=0;
    CHECK(strfmon(buf,sizeof buf,"%(+n",1.0)==-1 && errno==EINVAL);
    CHECK(gives("%n",-1234567.891,"-$1,234,567.89") && gives("%i",5.0,"USD 5.00") && gives("%=*#6n",1234.5," $**1,234.50"));
    CHECK(gives("%(#6n|%%",1234.5," $  1,234.50 |%"));
    CHECK(strfmon(buf,sizeof buf,"%n",1e200)==1+200+66+3);
    CHECK(setlocale(LC_ALL,"C"));
}
#endif
int main(void)
{
    shared();
#if defined(__GLIBC__) || defined(NPK)
    padding();
#endif
#ifdef NPK
    limits();
#endif
    return 0;
}
