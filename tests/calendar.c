#define _GNU_SOURCE
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#include <wchar.h>
#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)

static int shows(const struct tm *t, const char *fmt, const char *want) {
    char out[128];
    wchar_t wide[128], spec[32];
    size_t n=strlen(want);
    if (strftime(out,sizeof out,fmt,t)!=n || strcmp(out,want) || strftime(out,n,fmt,t)) return 0;
    for (size_t i=0; i==0 || fmt[i-1]; i++) spec[i]=(unsigned char)fmt[i];
    if (wcsftime(wide,n+1,spec,t)!=n || wide[n]) return 0;
    for (size_t i=0; i<n; i++) if (wide[i]!=(unsigned char)want[i]) return 0;
    return !wcsftime(wide,n,spec,t);
}
static int formats(void) {
    char buf[32];
    struct tm t={.tm_year=125,.tm_mon=6,.tm_mday=8,.tm_hour=14,.tm_min=5,.tm_sec=3,.tm_wday=2,.tm_yday=188};
    CHECK(!setenv("TZ","UTC0",1));
    tzset();
    CHECK(shows(&t,"%G-W%V-%u %g","2025-W28-2 25") && shows(&t,"%s","1751983503") && t.tm_hour==14);
    CHECK(shows(&t,"%010Y","0000002025"));
#ifdef NPK                              /* glibc lacks the + flag, and musl's wcsftime pads with 0 */
    CHECK(shows(&t,"%+5Y|%+4Y|%+10F|%+11F|%+3C","+2025|2025|2025-07-08|+2025-07-08|+20"));
#endif
#if defined NPK || defined __GLIBC__
    CHECK(shows(&t,"%_d|%-d|%-m"," 8|8|7") && shows(&t,"%_H%_5Y","14 2025"));
    CHECK(shows(&t,"%05d|%10a|%^a|%^B|%#p","00008|       Tue|TUE|JULY|pm"));
    CHECK(shows(&t,"%k|%l|%P|%12D|%^c","14| 2|pm|    07/08/25|TUE JUL  8 14:05:03 2025"));
#endif
    /* ISO weeks at both ends of a year. */
    static const struct { time_t at; const char *want; } weeks[]={
        {1104537600,"2004-W53-6 04"},{1230768000,"2009-W01-4 09"},{1262304000,"2009-W53-5 09"},
        {1293840000,"2010-W52-6 10"},{1325376000,"2011-W52-7 11"},{1735516800,"2025-W01-1 25"},{1767225600,"2026-W01-4 26"}};
    for (size_t i=0; i<sizeof weeks/sizeof *weeks; i++) {
        struct tm w;
        CHECK(gmtime_r(&weeks[i].at,&w) && shows(&w,"%G-W%V-%u %g",weeks[i].want));
    }
    /* Missing and impossible fields do not empty the rest of the text. */
    struct tm none={.tm_year=120,.tm_mday=1};
#ifndef __GLIBC__
    CHECK(shows(&none,"%Y [%Z]","2020 []"));
#endif
    none.tm_isdst=-1;
    CHECK(shows(&none,"%Y [%z]","2020 []"));
    none.tm_mon=12;
    none.tm_wday=7;
    CHECK(strftime(buf,sizeof buf,"%a %b %d",&none)==6);
    volatile size_t whole=-1;
    CHECK(strftime(buf,whole,"%Y",&t)==4 && !strcmp(buf,"2025"));
    return 0;
}
/* Fields outside the input stay as they were. */
static int reads(const char *s, const char *fmt, int year, int mon, int day, int hour) {
    struct tm t={.tm_hour=-1};
    char *tail=strptime(s,fmt,&t);
    return tail && !*tail && t.tm_year==year && t.tm_mon==mon && t.tm_mday==day && t.tm_hour==hour;
}
static int inputs(void) {
    struct tm t={0};
    CHECK(reads("13:00 PM","%H:%M %p",0,0,0,13) && reads("11:00 PM","%I:%M %p",0,0,0,23));
    CHECK(reads("2025 7 8","%Y %m %d",125,6,8,-1) && strptime("27","%U",&t) && !strptime("54","%U",&t));
#if defined NPK || defined __GLIBC__
    CHECK(reads("PM 11:00","%p %I:%M",0,0,0,23) && reads("\t8","%d",0,0,8,-1) && strptime("27","%W",&t));
    CHECK(reads("2025 27 2","%Y %U %w",125,6,8,-1) && reads("2025 27 2","%Y %W %u",125,6,8,-1));
    CHECK(reads("2025 01 0","%Y %U %w",125,0,5,-1) && reads("2024 53 1","%Y %W %u",124,11,30,-1));
    CHECK(reads("1752000123","%s",125,6,8,18) && reads("2025-W28-2 25","%G-W%V-%u %g",0,0,0,-1));
    CHECK(reads(" 5","%k",0,0,0,5) && reads("GMT 8","%Z %d",0,0,8,-1));
    static const struct { const char *s; long offset; } zones[]={
        {"Z",0},{"+0200",7200},{"-05:30",-19800},{"+09",32400}};
    for (size_t i=0; i<sizeof zones/sizeof *zones; i++)
        CHECK(strptime(zones[i].s,"%z",&t) && t.tm_gmtoff==zones[i].offset);
    CHECK(!strptime("0200","%z",&t) && !strptime("+2","%z",&t) && !strptime("+0260","%z",&t));
#endif
    return 0;
}
/* Each row gives the UTC offset and name for 2025-01-01 and 2025-07-08. */
static int rules(void) {
    static const struct { const char *zone; long off[2]; const char *name[2]; } row[]={
        {"",{0,0},{"UTC","UTC"}},
        {":EST5EDT,M3.2.0,M11.1.0",{-18000,-14400},{"EST","EDT"}},
        {"EST5EDT,M3.2.0",{-18000,-14400},{"EST","EDT"}},
        {"AAA5BBB,J60,J300",{-18000,-14400},{"AAA","BBB"}},
        {"<+03>-3",{10800,10800},{"+03","+03"}}};
    const time_t at[]={1735689600,1752000000};
    for (size_t i=0; i<sizeof row/sizeof *row; i++) for (int j=0; j<2; j++) {
        struct tm t;
#if !defined NPK && !defined __GLIBC__
        if (i==1 || i==2) continue;     /* musl reads a file name, and needs both dates */
#endif
        CHECK(!setenv("TZ",row[i].zone,1));
        tzset();
        CHECK(localtime_r(&at[j],&t));
        CHECK(t.tm_gmtoff==row[i].off[j] && !strcmp(t.tm_zone,row[i].name[j]));
    }
#ifdef NPK
    /* Impossible dates make the whole rule unusable, also for tzname. */
    CHECK(!setenv("TZ","AAA3BBB,M13.1.0,M3.1.0",1));
    tzset();
    CHECK(!timezone && !daylight && !strcmp(tzname[0],"UTC") && !strcmp(tzname[1],"UTC"));
    CHECK(!strcmp(localtime(&at[0])->tm_zone,"UTC"));
#endif
    /* A failed conversion leaves the caller's fields alone. */
    struct tm t={.tm_year=INT_MAX,.tm_mon=11,.tm_mday=32,.tm_hour=5}, keep=t;
    errno=0;
    CHECK(timegm(&t)==-1 && errno==EOVERFLOW && !memcmp(&t,&keep,sizeof t));
    CHECK(mktime(&t)==-1 && !memcmp(&t,&keep,sizeof t));
    return 0;
}
/* time and gettimeofday follow clock_gettime instead of the last tick. */
static int clocks(void) {
    struct timespec before, after;
    struct timeval v;
    int zone[2]={1,1};
    for (int i=0; i<20000; i++) {
        CHECK(!clock_gettime(CLOCK_REALTIME,&before) && !gettimeofday(&v,NULL) && !clock_gettime(CLOCK_REALTIME,&after));
        long low=before.tv_sec*1000000L+before.tv_nsec/1000, now=v.tv_sec*1000000L+v.tv_usec;
        CHECK(low<=now && now<=after.tv_sec*1000000L+after.tv_nsec/1000);
#ifndef __GLIBC__
        time_t out=-1, s=time(&out);
        CHECK(s==out && s>=after.tv_sec);
#endif
    }
    CHECK(!gettimeofday(&v,(void *)zone) && v.tv_sec>=before.tv_sec);
    return 0;
}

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
#if defined NPK || defined __GLIBC__
    /* A caller who insists gets the shift of 1970 in 2024 too. */
    for (int dst=-1; dst<=1; dst++) {
        t=(struct tm){.tm_year=124,.tm_mday=1,.tm_isdst=dst};
        CHECK(mktime(&t)==1704067200L-(dst>0)*3600 && t.tm_isdst==0 && t.tm_hour==(dst>0?23:0));
    }
#endif
    CHECK(!unlink("fixture.tz"));
    int line;
    (void)((line=formats()) || (line=inputs()) || (line=rules()) || (line=clocks()));
    return line;
}
