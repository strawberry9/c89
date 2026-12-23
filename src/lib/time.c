/* time.c - clocks, calendar arithmetic and time zones.
 *
 * The local zone comes from TZ, a POSIX rule or the name of a zone file, or
 * else from /etc/localtime.  Without any of these it is UTC. */
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "internal.h"

/* ---- clocks ---- */

time_t time(time_t *t)
{
    long now[2];

    SYS2(SYS_CLOCK_GETTIME, 0, now);
    if (t)
        *t = now[0];
    return now[0];
}

clock_t clock(void)
{
    long used[2];

    SYS2(SYS_CLOCK_GETTIME, 2, used); /* CPU time of the process */
    return used[0] * 1000000 + used[1] / 1000;
}

double difftime(time_t a, time_t b)
{
    return (double)(a - b);
}

/* ---- calendar ---- */

static long floor_div(long a, long b)
{
    return a / b - (a % b < 0);
}

/* Days from 1970-01-01; month counts from 0 and may be out of range. */
static long days_from_civil(long y, long month, long day)
{
    long era, yoe, m;

    y += floor_div(month, 12);
    m = month - floor_div(month, 12) * 12;
    /* count years from March, so that leap days come last */
    if (m < 2)
        y--;
    m = (m + 10) % 12;
    era = floor_div(y, 400);
    yoe = y - era * 400;
    return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100
        + (153 * m + 2) / 5 + day - 1 - 719468;
}

/* Broken-down UTC time. */
static void split(long t, struct tm *tm)
{
    long days, z, era, doe, yoe, doy, m, y;

    days = floor_div(t, 86400);
    t -= days * 86400;
    tm->tm_hour = (int)(t / 3600);
    tm->tm_min = (int)(t / 60 % 60);
    tm->tm_sec = (int)(t % 60);
    tm->tm_wday = (int)((days + 4) - floor_div(days + 4, 7) * 7);
    z = days + 719468;
    era = floor_div(z, 146097);
    doe = z - era * 146097;
    yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    m = (5 * doy + 2) / 153;
    tm->tm_mday = (int)(doy - (153 * m + 2) / 5 + 1);
    m = (m + 2) % 12;
    y = yoe + era * 400 + (m < 2);
    tm->tm_mon = (int)m;
    tm->tm_year = (int)(y - 1900);
    tm->tm_yday = (int)(days - days_from_civil(y, 0, 1));
}

/* ---- time zones ---- */

typedef struct Rule {         /* when daylight saving starts or ends */
    int kind;                 /* 'M', 'J' or 'D' for a plain day number */
    int month, week, day;
    long time;
} Rule;

typedef struct Posix {
    int valid;
    char std[12], dst[12];
    long std_off, dst_off;    /* seconds east of UTC */
    int has_dst;
    Rule start, end;
} Posix;

typedef struct Local {        /* the zone's state at some instant */
    long off;
    int is_dst;
    const char *name;
} Local;

static Posix rules;
static const Uchar *zone_data;        /* version 1 or 2+ data block */
static long zone_times, zone_types, zone_size;    /* counts, time size */

static const char *zone_name(const char *s, char *out)
{
    int n, quoted;

    quoted = *s == '<';
    if (quoted)
        s++;
    for (n = 0; quoted ? *s && *s != '>' : isalpha((Uchar)*s); s++)
        if (n < 11)
            out[n++] = *s;
    out[n] = 0;
    if (quoted && *s)
        s++;
    return n >= 3 ? s : NULL;
}

/* [+-]hh[:mm[:ss]] in seconds */
static const char *zone_time(const char *s, long *t)
{
    int neg;
    long unit;

    neg = 0;
    if (*s == '+' || *s == '-')
        neg = *s++ == '-';
    if (!isdigit((Uchar)*s))
        return NULL;
    *t = 0;
    for (unit = 3600; unit; unit /= 60) {
        *t += strtol(s, (char **)&s, 10) * unit;
        if (*s != ':' || !isdigit((Uchar)s[1]) || unit == 1)
            break;
        s++;
    }
    if (neg)
        *t = -*t;
    return s;
}

static const char *zone_rule(const char *s, Rule *r)
{
    if (*s++ != ',')
        return NULL;
    r->kind = 'D';
    if (*s == 'M' || *s == 'J')
        r->kind = *s++;
    if (!isdigit((Uchar)*s))
        return NULL;
    r->day = (int)strtol(s, (char **)&s, 10);
    if (r->kind == 'M') {
        r->month = r->day;
        if (*s != '.')
            return NULL;
        r->week = (int)strtol(s + 1, (char **)&s, 10);
        if (*s != '.')
            return NULL;
        r->day = (int)strtol(s + 1, (char **)&s, 10);
    }
    r->time = 7200;
    return *s == '/' ? zone_time(s + 1, &r->time) : s;
}

/* std offset [dst [offset] [,start[/time],end[/time]]] */
static int parse_posix(const char *s, Posix *p)
{
    memset(p, 0, sizeof *p);
    if ((s = zone_name(s, p->std)) == NULL
        || (s = zone_time(s, &p->std_off)) == NULL)
        return 0;
    p->std_off = -p->std_off;
    p->valid = 1;
    if (!*s)
        return 1;
    if ((s = zone_name(s, p->dst)) == NULL)
        return p->valid = 0;
    p->has_dst = 1;
    p->dst_off = p->std_off + 3600;
    if (*s && *s != ',') {
        if ((s = zone_time(s, &p->dst_off)) == NULL)
            return p->valid = 0;
        p->dst_off = -p->dst_off;
    }
    if (!*s)
        s = ",M3.2.0,M11.1.0";
    if ((s = zone_rule(s, &p->start)) == NULL
        || (s = zone_rule(s, &p->end)) == NULL || *s)
        return p->valid = 0;
    return 1;
}

/* When a rule applies in year y, in local time as seconds since 1970. */
static long rule_time(const Rule *r, long y)
{
    long day, first, last;

    if (r->kind == 'M') {
        first = days_from_civil(y, r->month - 1, 1);
        last = days_from_civil(y, r->month, 1);
        day = first + 4 - floor_div(first + 4, 7) * 7;   /* week day */
        day = first + (r->day - day + 7) % 7 + (r->week - 1) * 7;
        while (day >= last)
            day -= 7;
    } else {
        day = days_from_civil(y, 0, 1) + r->day;
        if (r->kind == 'J'            /* February 29 is never counted */
            && (r->day < 60 || days_from_civil(y, 2, 1)
                - days_from_civil(y, 1, 1) == 28))
            day--;
    }
    return day * 86400 + r->time;
}

static void posix_local(long t, Local *l)
{
    struct tm tm;
    long start, end;

    l->off = rules.std_off;
    l->is_dst = 0;
    l->name = rules.std;
    if (!rules.has_dst)
        return;
    split(t + rules.std_off, &tm);
    start = rule_time(&rules.start, tm.tm_year + 1900L) - rules.std_off;
    end = rule_time(&rules.end, tm.tm_year + 1900L) - rules.dst_off;
    if (start < end ? t >= start && t < end : t >= start || t < end) {
        l->off = rules.dst_off;
        l->is_dst = 1;
        l->name = rules.dst;
    }
}

static long big_endian(const Uchar *p, int n)
{
    long v;

    v = (signed char)*p++;
    while (--n > 0)
        v = v * 256 + *p++;
    return v;
}

/* Use a zone file (RFC 8536).  Its contents stay in memory. */
static int read_zone(const char *path)
{
    enum { MAX = 65536 };
    static char footer[64];
    char *p;
    const char *q, *e;
    long fd, n, got, need;
    int i, k;
    long c[6];                /* isut, isstd, leap, time, type, char */

    fd = SYS3(SYS_OPEN, path, O_RDONLY, 0);
    if (fd < 0)
        return 0;
    p = __pages(MAX);
    n = 0;
    if (p)
        while ((got = SYS3(SYS_READ, fd, p + n, MAX - n)) > 0)
            n += got;
    SYS1(SYS_CLOSE, fd);
    if (!p)
        return 0;
    q = p;
    for (k = 4;; k = 8) {
        if (n - (q - p) < 44 || memcmp(q, "TZif", 4) != 0)
            goto bad;
        for (i = 0; i < 6; i++) {
            c[i] = big_endian((const Uchar *)q + 20 + i * 4, 4);
            if (c[i] < 0 || c[i] > MAX)
                goto bad;
        }
        need = c[3] * (k + 1) + c[4] * 6 + c[5] + c[2] * (k + 4) + c[1]
            + c[0];
        if (n - (q - p) - 44 < need || c[4] == 0)
            goto bad;
        if (k == 8 || q[4] == 0)
            break;
        q += 44 + need;               /* on to the 64-bit block */
    }
    zone_data = (const Uchar *)q + 44;
    zone_times = c[3];
    zone_types = c[4];
    zone_size = k;
    q += 44 + need;
    if (k == 8 && q < p + n && *q == '\n') {
        for (e = ++q; e < p + n && *e != '\n'; e++)
            ;
        if (e - q < (long)sizeof footer) {
            memcpy(footer, q, (size_t)(e - q));
            footer[e - q] = 0;
            parse_posix(footer, &rules);
        }
    }
    return 1;
bad:
    SYS2(SYS_MUNMAP, p, MAX);
    return 0;
}

static void load_zone(void)
{
    static char current[256];
    static int loaded;
    const char *tz;
    char path[300];

    tz = getenv("TZ");
    if (!tz)
        tz = "\n";                    /* cannot be a real value */
    if (strlen(tz) >= sizeof current)
        tz = "";
    if (loaded && strcmp(tz, current) == 0)
        return;
    loaded = 1;
    strcpy(current, tz);
    zone_data = NULL;
    memset(&rules, 0, sizeof rules);
    if (*tz == '\n') {
        read_zone("/etc/localtime");
        return;
    }
    if (*tz != ':' && parse_posix(tz, &rules))
        return;
    memset(&rules, 0, sizeof rules);
    if (*tz == ':')
        tz++;
    if (!*tz || strstr(tz, ".."))
        return;
    strcpy(path, *tz == '/' ? "" : "/usr/share/zoneinfo/");
    strcat(path, tz);
    read_zone(path);
}

static void find_local(long t, Local *l)
{
    const Uchar *types;
    long lo, hi, mid, type, i;

    if (zone_data) {
        types = zone_data + zone_times * (zone_size + 1);
        lo = 0;                       /* transitions at or before t */
        hi = zone_times;
        while (lo < hi) {
            mid = (lo + hi) / 2;
            if (big_endian(zone_data + mid * zone_size, (int)zone_size)
                <= t)
                lo = mid + 1;
            else
                hi = mid;
        }
        if (lo < zone_times || !rules.valid) {
            type = 0;
            if (lo > 0)
                type = zone_data[zone_times * zone_size + lo - 1];
            else
                for (i = 0; i < zone_types; i++)
                    if (!types[i * 6 + 4]) {
                        type = i;     /* first standard time */
                        break;
                    }
            if (type < zone_types) {
                l->off = big_endian(types + type * 6, 4);
                l->is_dst = types[type * 6 + 4];
                l->name = (const char *)types + zone_types * 6
                    + types[type * 6 + 5];
                return;
            }
        }
    }
    if (rules.valid) {
        posix_local(t, l);
        return;
    }
    l->off = 0;
    l->is_dst = 0;
    l->name = "UTC";
}

/* ---- conversion ---- */

static struct tm shared;

struct tm *gmtime(const time_t *t)
{
    split(*t, &shared);
    shared.tm_isdst = 0;
    shared.__tm_gmtoff = 0;
    shared.__tm_zone = "GMT";
    return &shared;
}

static void to_local(long t, struct tm *tm)
{
    Local l;

    find_local(t, &l);
    split(t + l.off, tm);
    tm->tm_isdst = l.is_dst;
    tm->__tm_gmtoff = l.off;
    tm->__tm_zone = l.name;
}

struct tm *localtime(const time_t *t)
{
    load_zone();
    to_local(*t, &shared);
    return &shared;
}

time_t mktime(struct tm *tm)
{
    long wall, t, i;
    Local before, after, l;

    load_zone();
    wall = days_from_civil(tm->tm_year + 1900L, tm->tm_mon, tm->tm_mday)
        * 86400 + tm->tm_hour * 3600L + tm->tm_min * 60L + tm->tm_sec;
    find_local(wall - 86400, &before);
    find_local(wall + 86400, &after);
    t = wall - before.off;
    find_local(t, &l);
    if (before.off != after.off
        && (l.off != before.off
            || (tm->tm_isdst >= 0 && l.is_dst != (tm->tm_isdst > 0)))) {
        long u;
        Local m;

        u = wall - after.off;
        find_local(u, &m);
        /* if neither works the time was skipped; stay with `before` */
        if (m.off == after.off) {
            t = u;
            l = m;
        }
    }
    if (tm->tm_isdst >= 0 && l.is_dst != (tm->tm_isdst > 0))
        /* the caller means the other kind of time: find its offset */
        for (i = 1; i <= 16; i++) {
            find_local(t + (i % 2 ? i / 2 + 1 : -(i / 2)) * 86400L * 45,
                       &after);
            if (after.is_dst == (tm->tm_isdst > 0)) {
                t = wall - after.off;
                break;
            }
        }
    to_local(t, tm);
    return t;
}

/* ---- text ---- */

static const char week_days[7][10] = {
    "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday",
    "Saturday"
};
static const char months[12][10] = {
    "January", "February", "March", "April", "May", "June", "July",
    "August", "September", "October", "November", "December"
};

static const char *day_name(int n)
{
    return n >= 0 && n < 7 ? week_days[n] : "???";
}

static const char *month_name(int n)
{
    return n >= 0 && n < 12 ? months[n] : "???";
}

char *asctime(const struct tm *tm)
{
    static char s[96];

    sprintf(s, "%.3s %.3s%3d %.2d:%.2d:%.2d %ld\n", day_name(tm->tm_wday),
            month_name(tm->tm_mon), tm->tm_mday, tm->tm_hour, tm->tm_min,
            tm->tm_sec, tm->tm_year + 1900L);
    return s;
}

char *ctime(const time_t *t)
{
    return asctime(localtime(t));
}

size_t strftime(char *out, size_t max, const char *fmt, const struct tm *tm)
{
    char piece[128];
    const char *s;
    size_t n, len;
    int hour12;

    n = 0;
    hour12 = tm->tm_hour % 12 ? tm->tm_hour % 12 : 12;
    for (; *fmt; fmt++) {
        s = piece;
        piece[0] = *fmt;
        piece[1] = 0;
        if (*fmt == '%') {
            switch (*++fmt) {
            case 'a': sprintf(piece, "%.3s", day_name(tm->tm_wday)); break;
            case 'A': s = day_name(tm->tm_wday); break;
            case 'b': sprintf(piece, "%.3s", month_name(tm->tm_mon)); break;
            case 'B': s = month_name(tm->tm_mon); break;
            case 'c':
                sprintf(piece, "%.3s %.3s %2d %02d:%02d:%02d %ld",
                        day_name(tm->tm_wday), month_name(tm->tm_mon),
                        tm->tm_mday, tm->tm_hour, tm->tm_min, tm->tm_sec,
                        tm->tm_year + 1900L);
                break;
            case 'd': sprintf(piece, "%02d", tm->tm_mday); break;
            case 'H': sprintf(piece, "%02d", tm->tm_hour); break;
            case 'I': sprintf(piece, "%02d", hour12); break;
            case 'j': sprintf(piece, "%03d", tm->tm_yday + 1); break;
            case 'm': sprintf(piece, "%02d", tm->tm_mon + 1); break;
            case 'M': sprintf(piece, "%02d", tm->tm_min); break;
            case 'p': s = tm->tm_hour < 12 ? "AM" : "PM"; break;
            case 'S': sprintf(piece, "%02d", tm->tm_sec); break;
            case 'U':
                sprintf(piece, "%02d", (tm->tm_yday + 7 - tm->tm_wday) / 7);
                break;
            case 'w': sprintf(piece, "%d", tm->tm_wday); break;
            case 'W':
                sprintf(piece, "%02d",
                        (tm->tm_yday + 7 - (tm->tm_wday + 6) % 7) / 7);
                break;
            case 'x':
                sprintf(piece, "%02d/%02d/%02d", tm->tm_mon + 1,
                        tm->tm_mday, (tm->tm_year % 100 + 100) % 100);
                break;
            case 'X':
                sprintf(piece, "%02d:%02d:%02d", tm->tm_hour, tm->tm_min,
                        tm->tm_sec);
                break;
            case 'y':
                sprintf(piece, "%02d", (tm->tm_year % 100 + 100) % 100);
                break;
            case 'Y': sprintf(piece, "%ld", tm->tm_year + 1900L); break;
            case 'Z': s = tm->tm_isdst >= 0 && tm->__tm_zone ? tm->__tm_zone : "";
                break;
            case '%': break;
            case 0: fmt--; break;
            default:
                piece[1] = *fmt;
                piece[2] = 0;
            }
        }
        len = strlen(s);
        if (n + len >= max)
            return 0;
        memcpy(out + n, s, len);
        n += len;
    }
    if (n >= max)
        return 0;
    out[n] = 0;
    return n;
}
