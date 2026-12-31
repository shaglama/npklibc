/* The same exact input and print workloads in each static executable. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include "timer.h"

int main(void) {
    const unsigned long reps=50000;
    unsigned long row[7]={reps,0,0,0,0,0,0};
    volatile double positive=2.25, negative=-3.125;
    unsigned long start=now();
    for (unsigned long i=0;i<reps;i++)
        if (sqrt(positive)!=1.5) return 1;
    row[1]=now()-start;
    start=now();
    for (unsigned long i=0;i<reps;i++)
        if (floor(negative)!=-4) return 2;
    row[2]=now()-start;
    start=now();
    for (unsigned long i=0;i<reps;i++)
        if (strtod("1234.56",NULL)!=1234.56) return 3;
    row[3]=now()-start;
    start=now();
    for (unsigned long i=0;i<reps;i++)
        if (strtod("3.1415926535897931e-201",NULL)!=3.1415926535897931e-201) return 4;
    row[4]=now()-start;
    char text[64];
    start=now();
    for (unsigned long i=0;i<reps;i++)
        if (snprintf(text,sizeof text,"%.17g",3.141592653589793)!=18) return 5;
    row[5]=now()-start;
    if (strcmp(text,"3.1415926535897931")) return 6;
    start=now();
    for (unsigned long i=0;i<reps;i++) {
        double value;
        if (sscanf("1234.56","%lf",&value)!=1 || value!=1234.56) return 7;
    }
    row[6]=now()-start;
    return write(1,row,sizeof row)!=sizeof row;
}
