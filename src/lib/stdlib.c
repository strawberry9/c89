/* stdlib.c - integer arithmetic and conversion, random numbers, searching,
 * environment and multibyte functions */
#include <ctype.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include "internal.h"

int abs(int n) { return n < 0 ? -n : n; }
long labs(long n) { return n < 0 ? -n : n; }

div_t div(int a, int b)
{
    div_t r;

    r.quot = a / b;                   /* idiv truncates toward zero */
    r.rem = a % b;
    return r;
}

ldiv_t ldiv(long a, long b)
{
    ldiv_t r;

    r.quot = a / b;
    r.rem = a % b;
    return r;
}

static int digit(int c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'z')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'Z')
        return c - 'A' + 10;
    return 99;
}

Ulong __parse_int(const char *s, char **end, int base, int *neg, int *over)
{
    const char *p;
    Ulong v;
    int d, any;

    *neg = *over = 0;
    v = 0;
    any = 0;
    if (base < 0 || base == 1 || base > 36) {
        errno = E_INVAL;
        if (end)
            *end = (char *)s;
        return 0;
    }
    for (p = s; isspace((Uchar)*p); p++)
        ;
    if (*p == '+' || *p == '-')
        *neg = *p++ == '-';
    if ((base == 0 || base == 16) && *p == '0'
        && (p[1] == 'x' || p[1] == 'X') && digit(p[2]) < 16) {
        base = 16;
        p += 2;
    }
    if (base == 0)
        base = *p == '0' ? 8 : 10;
    for (; (d = digit(*p)) < base; p++) {
        if (v > (ULONG_MAX - (Ulong)d) / (Ulong)base)
            *over = 1;
        v = v * (Ulong)base + (Ulong)d;
        any = 1;
    }
    if (end)
        *end = (char *)(any ? p : s);
    return v;
}

long strtol(const char *s, char **end, int base)
{
    int neg, over;
    Ulong v;

    v = __parse_int(s, end, base, &neg, &over);
    if (over || v > (Ulong)LONG_MAX + (Ulong)neg) {
        errno = ERANGE;
        return neg ? LONG_MIN : LONG_MAX;
    }
    return neg ? (long)-v : (long)v;
}

unsigned long strtoul(const char *s, char **end, int base)
{
    int neg, over;
    Ulong v;

    v = __parse_int(s, end, base, &neg, &over);
    if (over) {
        errno = ERANGE;
        return ULONG_MAX;
    }
    return neg ? -v : v;
}

int atoi(const char *s) { return (int)strtol(s, NULL, 10); }
long atol(const char *s) { return strtol(s, NULL, 10); }

/* ---- random numbers ---- */

static Ulong seed = 1;

void srand(unsigned int s)
{
    seed = s;
}

/* A 64-bit linear congruential generator, using its best bits. */
int rand(void)
{
    seed = seed * 6364136223846793005UL + 1442695040888963407UL;
    return (int)(seed >> 33);
}

/* ---- searching ---- */

void *bsearch(const void *key, const void *base, size_t n, size_t size,
              int (*cmp)(const void *, const void *))
{
    const char *p, *mid;
    int c;

    p = base;
    while (n > 0) {
        mid = p + n / 2 * size;
        c = (*cmp)(key, mid);
        if (c == 0)
            return (void *)mid;
        if (c > 0) {
            p = mid + size;
            n -= n / 2 + 1;
        } else {
            n /= 2;
        }
    }
    return NULL;
}

/* ---- environment ---- */

char *getenv(const char *name)
{
    char **e;
    size_t n;

    n = strlen(name);
    if (__environ && n > 0)
        for (e = __environ; *e; e++)
            if (strncmp(*e, name, n) == 0 && (*e)[n] == '=')
                return *e + n + 1;
    return NULL;
}

/* ---- multibyte characters: one byte each ---- */

size_t __ctype_get_mb_cur_max(void)
{
    return 1;
}

int mbtowc(wchar_t *w, const char *s, size_t n)
{
    if (!s)
        return 0;                     /* no shift states */
    if (n == 0)
        return -1;
    if (w)
        *w = (Uchar)*s;
    return *s != 0;
}

int mblen(const char *s, size_t n)
{
    return mbtowc(NULL, s, n);
}

int wctomb(char *s, wchar_t w)
{
    if (!s)
        return 0;
    if (w < 0 || w > 255)
        return -1;
    *s = (char)w;
    return 1;
}

size_t mbstowcs(wchar_t *d, const char *s, size_t n)
{
    size_t i;

    if (!d)
        return strlen(s);
    for (i = 0; i < n; i++)
        if ((d[i] = (Uchar)s[i]) == 0)
            break;
    return i;
}

size_t wcstombs(char *d, const wchar_t *s, size_t n)
{
    size_t i;

    for (i = 0; !d || i < n; i++) {
        if (s[i] < 0 || s[i] > 255)
            return (size_t)-1;
        if (d)
            d[i] = (char)s[i];
        if (s[i] == 0)
            break;
    }
    return i;
}
