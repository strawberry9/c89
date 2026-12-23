/* mktime normalization, gmtime, asctime, strftime; everything but the last part in UTC. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
static const char *const zones[] = {
    "UTC0", "EST5EDT,M3.2.0,M11.1.0", "CET-1CEST,M3.5.0,M10.5.0/3", "AEST-10AEDT,M10.1.0,M4.1.0/3", "IST-5:30", "NST3:30NDT,M3.2.0/0:01,M11.1.0/0:01", "XYZ4ABC2,J60/1,J300/2:30", "QQQ0RRR,59,299", "PST8PDT7,M4.1.0/02:00:00,M10.5.0/02:00:00", "AAA-13:45:30", "America/New_York", "Europe/London", "Asia/Kolkata", "Australia/Sydney", "America/Sao_Paulo", "Asia/Tokyo" };
static void show(const char *what, const struct tm *t) { printf("%s %04d-%02d-%02d %02d:%02d:%02d wday %d yday %d dst %d\n", what, t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec, t->tm_wday, t->tm_yday, t->tm_isdst); }
static struct tm mk(int y, int mo, int d, int h, int mi, int s, int dst) { struct tm t; memset(&t, 0, sizeof t); t.tm_year = y - 1900; t.tm_mon = mo - 1; t.tm_mday = d; t.tm_hour = h; t.tm_min = mi; t.tm_sec = s; t.tm_isdst = dst; return t; }
static struct tm tm_now(time_t *c) { time_t r = time(c); if (r != *c) puts("time() and its argument differ"); return *gmtime(&r); }
static void norm(int y, int mo, int d, int h, int mi, int s) { struct tm t = mk(y, mo, d, h, mi, s, 0); time_t r = mktime(&t); char b[50]; sprintf(b, "%d/%d/%d %d:%d:%d -> %ld", y, mo, d, h, mi, s, (long)r); show(b, &t); }
static int utc(void)
{
    static const char *const f = "%a|%A|%b|%B|%d|%H|%I|%j|%m|%M|%p|%S|%U|%w|%W|%y|%Y|%%"; char b[300]; int i; struct tm t, *p; time_t c; size_t n; long bad = 0;
    norm(2000, 2, 30, 0, 0, 0); norm(1999, 14, 1, 0, 0, 0); norm(2001, 1, 0, 0, 0, 0); norm(2001, -3, -5, -7, -11, -13); norm(1970, 1, 1, 0, 0, 100000); norm(2000, 3, 0, 23, 59, 60); norm(1900, 3, 0, 12, 0, 0); norm(2100, 2, 29, 12, 0, 0); norm(1969, 12, 31, 23, 59, 58); norm(1995, 1, 1000, 0, 0, 0); norm(1995, 100, 1, 0, 0, 0); norm(1995, 1, 1, 100000, 0, 0); norm(1995, 1, 1, 0, -1000000, 0); norm(1901, 12, 13, 20, 45, 52); norm(2038, 1, 19, 3, 14, 8); norm(2400, 2, 29, 0, 0, 0);
    for (i = -400; i < 900; i++) { long secs = i * 7654321L * 3; c = secs; t = *gmtime(&c); if (mktime(&t) != c) bad++; if (difftime(mktime(&t), 0) != (double)secs) bad++; } printf("%ld bad\n", bad);
    for (i = 0; i < 14; i++) { static const int y[] = { 1995, 1996, 2000, 2001, 2005, 2006, 2010, 2012, 1999, 2004, 2015, 2017, 2020, 2021 }; t = mk(y[i], 1, 1, i, 0, 0, 0); mktime(&t); n = strftime(b, 300, f, &t); printf("%s %d\n", b, (int)(n - strlen(b))); t = mk(y[i], 12, 31, 23 - i, 59, i * 4, 0); mktime(&t); strftime(b, 300, f, &t); puts(b); t = mk(y[i], i % 12 + 1, 7 + i, 12, i, 1, 0); mktime(&t); strftime(b, 300, f, &t); puts(b); printf("%s", asctime(&t)); }
    t = mk(1994, 11, 6, 8, 49, 37, 0); c = mktime(&t); printf("%s%s", ctime(&c), asctime(gmtime(&c))); memset(b, '#', 20); n = strftime(b, 11, "%Y-%m-%d", &t); printf("%d %s\n", (int)n, b); printf("%d\n", (int)strftime(b, 10, "%Y-%m-%d", &t)); printf("%d\n", (int)strftime(b, 10, "", &t)); n = strftime(b, 100, "plain text, %d%d %m/%y", &t); printf("%d %s\n", (int)n, b); n = strftime(b, 100, "%c%x%X%Z", &t); printf("%d\n", n > 15); strftime(b, 100, "[%Z]", &t); puts(b);
    for (i = 1; i <= 12; i++) { t = mk(1996, i, 1, i * 2 - 1, 0, 0, 0); mktime(&t); strftime(b, 100, "%b %B %I%p %j %U %W %a; ", &t); printf("%s", b); } putchar('\n'); p = gmtime(&c); show("gmtime", p); p = localtime(&c); show("localtime", p); t = tm_now(&c); printf("%d %d %d\n", t.tm_year >= 124, c > 1000000000, (int)sizeof(time_t)); { clock_t k = clock(); volatile int x = 0; for (i = 0; i < 20000000; i++) x += i & 1; printf("%d\n", clock() > k); }
    return 0;
}
static int zone(const char *name)
{
    static const long base[] = { 0, 86400L * 180, 700000000, 954640000, 1000000000, 1078000000, 1162000000, 1200000000, 1300000000, 1341000000, 1500000000, 1700000000, 1720000000, 2000000000 }; int i, k; time_t t, u; struct tm tm, g; char b[80]; long off, prev; 
    printf("== %s\n", name);
    for (i = 0; i < 14; i++) { t = base[i]; tm = *localtime(&t); strftime(b, 80, "%Y-%m-%d %H:%M:%S %Z %a %j", &tm); printf("%ld %s %d", base[i], b, tm.tm_isdst); g = tm; g.tm_isdst = tm.tm_isdst; u = mktime(&g); printf(" %ld", (long)(u - t)); tm.tm_isdst = -1; tm.tm_mday += 40; tm.tm_hour = 12; u = mktime(&tm); printf(" %ld %d\n", (long)u, tm.tm_isdst); }
    /* find the transitions of three years, hour by hour, and look at the seconds around them */
    for (k = 0; k < 3; k++) { static const int years[] = { 1998, 2010, 2023 }; long start; g = mk(years[k], 1, 1, 0, 0, 0, -1); start = (long)mktime(&g); start -= start % 3600; for (prev = 99, i = 0; i < 366 * 24; i++) { long s = start + i * 3600L; t = s; tm = *localtime(&t); if (prev != 99 && tm.tm_isdst != prev) { long lo = s - 3600, hi = s; while (hi - lo > 1) { long mid = (lo + hi) / 2; t = mid; if (localtime(&t)->tm_isdst == prev) lo = mid; else hi = mid; } t = lo; tm = *localtime(&t); strftime(b, 80, "%Y-%m-%d %H:%M:%S %Z", &tm); printf("%s | ", b); u = mktime(&tm); printf("%ld | ", (long)(u - t)); t = hi; tm = *localtime(&t); strftime(b, 80, "%m-%d %H:%M:%S %Z", &tm); printf("%s | ", b); u = mktime(&tm); printf("%ld\n", (long)(u - t)); tm = *localtime(&t); prev = tm.tm_isdst; } else prev = tm.tm_isdst; } }
    /* the isdst presumption */
    { struct tm w = mk(2010, 1, 15, 12, 0, 0, 1), s = mk(2010, 7, 15, 12, 0, 0, 0); struct tm z = mk(2010, 1, 15, 12, 0, 0, -1), y = mk(2010, 7, 15, 12, 0, 0, -1); mktime(&z); mktime(&y); if (z.tm_isdst != y.tm_isdst) { if (z.tm_isdst == 0) { mktime(&w); mktime(&s); show("dst=1 in winter", &w); show("dst=0 in summer", &s); } } } t = 1234567890; strcpy(b, ctime(&t)); off = 0; printf("%s%ld\n", b, off); return 0;
}
int main(int argc, char **argv)
{
    char cmd[600]; int i;
    if (argc > 1) return strcmp(argv[1], "utc") ? zone(argv[1]) : utc();
    fflush(stdout); sprintf(cmd, "TZ=UTC0 '%s' utc", argv[0]); if (system(cmd)) puts("child failed");
    for (i = 0; i < (int)(sizeof zones / sizeof *zones); i++) { fflush(stdout); sprintf(cmd, "TZ='%s' '%s' '%s'", zones[i], argv[0], zones[i]); if (system(cmd)) puts("child failed"); }
    return 0;
}
