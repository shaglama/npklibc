#define _GNU_SOURCE
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)

int main(void) {
    struct timespec a,b,r;
    struct timeval tv;
    CHECK(!clock_getres(CLOCK_MONOTONIC,&r) && (r.tv_nsec || r.tv_sec));
    errno=EDOM;
    CHECK(!clock_gettime(CLOCK_MONOTONIC,&a) && errno==EDOM);
    CHECK(clock_gettime(99999,&b)==-1 && errno==EINVAL);
    struct timespec delay = {0,1000000};
    CHECK(!nanosleep(&delay,NULL) && !clock_nanosleep(CLOCK_MONOTONIC,0,&delay,NULL));
    CHECK(!clock_gettime(CLOCK_MONOTONIC,&b) && (b.tv_sec-a.tv_sec)*1000000000L+b.tv_nsec-a.tv_nsec >= 2000000);
    delay.tv_nsec = 1000000000;
    CHECK(nanosleep(&delay,NULL) < 0 && errno == EINVAL);
    CHECK(clock_nanosleep(CLOCK_MONOTONIC,0,&delay,NULL) == EINVAL);
    CHECK(!sleep(0) && clock() >= 0 && !gettimeofday(&tv,NULL));
    time_t now;
    CHECK(time(&now) != -1 && now >= tv.tv_sec && now <= tv.tv_sec+2);
    CHECK(timespec_get(&a,TIME_UTC) == TIME_UTC && timespec_get(&a,19) == 0);
    CHECK(difftime(1,-3) == 4.0 && difftime(-2,2) == -4.0);
    struct itimerval it = {{0,0},{0,0}};
    CHECK(!setitimer(ITIMER_REAL,&it,NULL) && !getitimer(ITIMER_REAL,&it) && !it.it_value.tv_sec);
    CHECK(alarm(0) == 0);
    const time_t points[] = {-2203891200L,-1,0,951782400,2147483648L,4107542400L};
    const char *dates[] = {"1900-03-01","1969-12-31","1970-01-01","2000-02-29","2038-01-19","2100-03-01"};
    char buf[128];
    struct tm t;
    for (int i=0; i<6; i++) {
        CHECK(gmtime_r(&points[i],&t) == &t && timegm(&t) == points[i]);
        CHECK(strftime(buf,11,"%F",&t) == 10 && !strcmp(buf,dates[i]));
        CHECK(!strftime(buf,10,"%F",&t));
    }
    /* Check a whole Gregorian cycle, including every century boundary,
       against a simple forward counter starting on Saturday 1600-01-01. */
    time_t tick=-11676096000L;
    int dow=6;
    const int lengths[]={31,28,31,30,31,30,31,31,30,31,30,31};
    for (int y=1600;y<2000;y++) {
        int yd=0, leap=(y%4==0 && (y%100!=0 || y%400==0));
        for (int m=0;m<12;m++) {
            for (int d=1;d<=lengths[m]+(leap && m==1);d++) {
                CHECK(gmtime_r(&tick,&t) && t.tm_year==y-1900 && t.tm_mon==m && t.tm_mday==d);
                CHECK(t.tm_yday==yd && t.tm_wday==dow);
                tick+=86400;
                yd++;
                dow=(dow+1)%7;
            }
        }
    }
    CHECK(tick==946684800L && dow==6);
    time_t huge = LONG_MAX;
    CHECK(!gmtime_r(&huge,&t) && errno == EOVERFLOW);
    for (time_t s=-12000000000L; s<12000000000L; s+=5432191) {
        CHECK(gmtime_r(&s,&t) && timegm(&t) == s);
        CHECK(strftime(buf,sizeof buf,"%Y%m%d%H%M%S %j %w",&t)==20);
        CHECK(fwrite(buf,1,20,stdout)==20);
    }
    CHECK(!setenv("TZ","UTC0",1)); tzset();
    time_t zero=0;
    CHECK(!strcmp(asctime(gmtime(&zero)), "Thu Jan  1 00:00:00 1970\n"));
    CHECK(!strcmp(ctime(&zero), "Thu Jan  1 00:00:00 1970\n"));
    CHECK(ctime_r(&zero,buf) && asctime_r(localtime(&zero),buf) && strlen(buf)==25);
    memset(&t,0,sizeof t);
    char *tail = strptime("29 February 2000 11:22:33 PM!","%d %B %Y %r",&t);
    CHECK(tail && *tail=='!' && t.tm_hour==23 && t.tm_mon==1 && t.tm_mday==29);
    CHECK(!strptime("2024-13-01","%F",&t));
    CHECK(!setenv("TZ","EST5EDT,M3.2.0/2,M11.1.0/2",1)); tzset();
    time_t stamp=1710053999;
    CHECK(localtime_r(&stamp,&t) && t.tm_hour==1 && t.tm_isdst==0);
    ++stamp;
    CHECK(localtime_r(&stamp,&t) && t.tm_hour==3 && t.tm_isdst==1);
    CHECK(strftime(buf,sizeof buf,"%F %T %z %Z",&t) && !strcmp(buf,"2024-03-10 03:00:00 -0400 EDT"));
    for (int dst=0; dst<=1; dst++) {
        struct tm fold={.tm_year=124,.tm_mon=10,.tm_mday=3,.tm_hour=1,.tm_min=30,.tm_isdst=dst};
        CHECK(mktime(&fold)==1730615400L-dst*3600 && fold.tm_isdst==dst);
    }
    /* Two explicit big-endian transitions and two local time types. */
    unsigned char zone[154] = {'T','Z','i','f','2',[35]=2,[39]=2,[43]=6,
        [47]=100,[51]=200,[52]=1,[53]=0,[62]=14,[63]=16,[64]=1,[65]=3,
        [66]='S',[67]='T',[69]='D',[70]='T'};
    memcpy(zone+72,zone,44);
    zone[123]=100; zone[131]=200;
    memcpy(zone+132,zone+52,20);
    zone[152]=zone[153]='\n';
    FILE *f=fopen("fixture.tz","wb");
    CHECK(f && fwrite(zone,1,sizeof zone,f)==sizeof zone && !fclose(f));
    char *absolute=realpath("fixture.tz",NULL);
    CHECK(absolute && !setenv("TZ",absolute,1)); free(absolute); tzset();
    for (stamp=99; stamp<=200; stamp++) {
        int dst=stamp>=100 && stamp<200;
        CHECK(localtime_r(&stamp,&t) && t.tm_hour==dst && t.tm_isdst==dst);
    }
    CHECK(!unlink("fixture.tz"));
    return 0;
}
