/* float.c - exact conversion between binary floating point and decimal.
 *
 * Both directions use plain multiple-precision integers.  That is slower
 * than the clever algorithms but obviously right: printed digits are
 * exact, and parsed numbers are correctly rounded. */
#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "internal.h"

typedef unsigned int Word;

/* Split a finite positive v into m * 2^*e, with m an integer. */
static Ulong split(long double v, int *e)
{
    Ulong m;
    unsigned short se;

    memcpy(&m, &v, 8);
    memcpy(&se, (char *)&v + 8, 2);
    se &= 0x7fff;
    *e = (se ? se : 1) - 16383 - 63;
    return m;
}

/* The inverse, for m with its top bit set or a subnormal exponent. */
static long double join(Ulong m, int e)
{
    long double v;
    unsigned short se;

    v = 0;
    e += 16383 + 63;
    se = (unsigned short)(m >> 63 ? e : 0);
    memcpy(&v, &m, 8);
    memcpy((char *)&v + 8, &se, 2);
    return v;
}

int __digits(long double v, char *d, int *exp)
{
    /* base 10^9, least significant first */
    Word big[1300];
    int n, e, i, k, step, count, point;
    Ulong m, carry;
    char part[9];

    *exp = 0;
    if (v == 0)
        return 0;
    m = split(v, &e);
    while (!(m & 1)) {
        m >>= 1;
        e++;
    }
    n = 0;
    while (m) {
        big[n++] = (Word)(m % 1000000000);
        m /= 1000000000;
    }
    point = 0;                        /* digits after the decimal point */
    if (e < 0)
        point = -e;                   /* m / 2^k = m * 5^k / 10^k */
    for (k = e < 0 ? -e : e; k > 0; k -= step) {
        Ulong f;

        if (e < 0) {
            step = k < 13 ? k : 13;
            for (f = 1, i = 0; i < step; i++)
                f *= 5;
        } else {
            step = k < 29 ? k : 29;
            f = 1UL << step;
        }
        carry = 0;
        for (i = 0; i < n; i++) {
            carry += big[i] * f;
            big[i] = (Word)(carry % 1000000000);
            carry /= 1000000000;
        }
        while (carry) {
            big[n++] = (Word)(carry % 1000000000);
            carry /= 1000000000;
        }
    }
    count = 0;
    for (i = n - 1; i >= 0; i--) {
        Word w;

        w = big[i];
        for (k = 8; k >= 0; k--) {
            part[k] = (char)('0' + w % 10);
            w /= 10;
        }
        for (k = 0; k < 9; k++)
            if (count || part[k] != '0')
                d[count++] = part[k];
    }
    *exp = count - 1 - point;
    while (d[count - 1] == '0')
        count--;
    return count;
}

/* ---- parsing ---- */

enum { WORDS = 2700 };                /* base 2^32, least significant first */

typedef struct Big {
    int n;
    Word w[WORDS];
} Big;

static void mul_add(Big *b, Word f, Word c)
{
    Ulong t;
    int i;

    t = c;
    for (i = 0; i < b->n; i++) {
        t += (Ulong)b->w[i] * f;
        b->w[i] = (Word)t;
        t >>= 32;
    }
    if (t)
        b->w[b->n++] = (Word)t;
}

static void mul_pow10(Big *b, int e)
{
    for (; e >= 9; e -= 9)
        mul_add(b, 1000000000, 0);
    for (; e > 0; e--)
        mul_add(b, 10, 0);
}

static int bit_length(const Big *b)
{
    Word t;
    int n;

    if (b->n == 0)
        return 0;
    n = (b->n - 1) * 32;
    for (t = b->w[b->n - 1]; t; t >>= 1)
        n++;
    return n;
}

static void shift_left(Big *b, int k)
{
    int i, words, bits;

    if (b->n == 0 || k == 0)
        return;
    words = k / 32;
    bits = k % 32;
    b->w[b->n] = 0;
    for (i = b->n; i >= 0; i--) {
        Ulong t;

        t = (Ulong)b->w[i] << 32 | (i > 0 ? b->w[i - 1] : 0);
        b->w[i + words] = (Word)(t << bits >> 32);
    }
    memset(b->w, 0, (size_t)words * sizeof *b->w);
    b->n += words + 1;
    while (b->n > 0 && b->w[b->n - 1] == 0)
        b->n--;
}

static void shift_right1(Big *b)
{
    int i;

    for (i = 0; i < b->n; i++)
        b->w[i] = b->w[i] >> 1
            | (i + 1 < b->n ? b->w[i + 1] << 31 : 0);
    if (b->n > 0 && b->w[b->n - 1] == 0)
        b->n--;
}

static int compare(const Big *a, const Big *b)
{
    int i;

    if (a->n != b->n)
        return a->n < b->n ? -1 : 1;
    for (i = a->n - 1; i >= 0; i--)
        if (a->w[i] != b->w[i])
            return a->w[i] < b->w[i] ? -1 : 1;
    return 0;
}

static void subtract(Big *a, const Big *b)
{
    int i;
    long t;

    t = 0;
    for (i = 0; i < a->n; i++) {
        t += (long)a->w[i] - (i < b->n ? (long)b->w[i] : 0);
        a->w[i] = (Word)t;
        t >>= 32;
    }
    while (a->n > 0 && a->w[a->n - 1] == 0)
        a->n--;
}

/* digits d[0..n-1] * 10^e, correctly rounded to `bits` bits */
static long double convert(const char *d, int n, int e, int bits)
{
    Big num, den;
    int i, s, low, c, top, inexact;
    Ulong q;

    /* the exponent of the lowest bit of the smallest number */
    low = bits == 24 ? -149 : bits == 53 ? -1074 : -16445;
    top = bits == 24 ? 128 : bits == 53 ? 1024 : 16384;
    if (n + e > 4940) {
        errno = ERANGE;
        return HUGE_VAL;
    }
    if (n + e < -4990) {
        errno = ERANGE;
        return 0;
    }
    num.n = den.n = 0;
    for (i = 0; i < n; i++)
        if (num.n == 0) {
            if (d[i] != '0') {
                num.w[0] = (Word)(d[i] - '0');
                num.n = 1;
            }
        } else {
            mul_add(&num, 10, (Word)(d[i] - '0'));
        }
    den.w[0] = 1;
    den.n = 1;
    if (e > 0)
        mul_pow10(&num, e);
    else
        mul_pow10(&den, -e);
    /* q = num * 2^s / den with s chosen so that q has `bits` bits */
    s = bits - (bit_length(&num) - bit_length(&den));
    if (s > -low)
        s = -low;
    for (;;) {
        /* scale den by 2^bits, i.e. just above the largest valid q */
        if (s >= 0)
            shift_left(&num, s);
        shift_left(&den, bits + (s < 0 ? -s : 0));
        if (compare(&num, &den) < 0)
            break;
        /* one bit too many */
        shift_left(&den, 1);
        s--;
        break;
    }
    q = 0;
    for (i = 0; i < bits; i++) {
        shift_right1(&den);
        q <<= 1;
        if (compare(&num, &den) >= 0) {
            subtract(&num, &den);
            q |= 1;
        }
    }
    /* num is now the remainder, scaled like den; round half to even */
    inexact = num.n != 0;
    shift_left(&num, 1);
    c = compare(&num, &den);
    if (c > 0 || (c == 0 && (q & 1))) {
        if (++q == 0) {               /* 2^64 */
            q = 1UL << 63;
            s--;
        }
    }
    if (q == 0) {
        errno = ERANGE;
        return 0;
    }
    if (bits < 64 && q >> (bits - 1) == 0 && inexact)
        errno = ERANGE;               /* subnormal */
    if (bits == 64 && !(q >> 63) && inexact)
        errno = ERANGE;
    s = -s;
    while (!(q >> 63) && s > -16445) {
        q <<= 1;
        s--;
    }
    if (s + 64 > top) {
        errno = ERANGE;
        return HUGE_VAL;
    }
    return join(q, s);
}

long double __parse_float(const char *str, char **end, int bits)
{
    static const double pow10[] = {
        1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11,
        1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22
    };
    char d[MAX_DIGITS + 2];
    const char *s, *t;
    int n, neg, any, point, lost;
    long e, x, xneg;
    Ulong m;
    double r;
    long double v;

    for (s = str; isspace((Uchar)*s); s++)
        ;
    neg = 0;
    if (*s == '+' || *s == '-')
        neg = *s++ == '-';
    n = any = point = lost = 0;
    e = 0;
    for (;; s++) {
        if (*s == '.' && !point) {
            point = 1;
            continue;
        }
        if (!isdigit((Uchar)*s))
            break;
        any = 1;
        if (point)
            e--;
        if (n == 0 && *s == '0')
            continue;
        if (n < MAX_DIGITS) {
            d[n++] = *s;
        } else {
            e++;
            if (*s != '0')
                lost = 1;
        }
    }
    if (!any) {
        if (end)
            *end = (char *)str;
        return 0;
    }
    if (*s == 'e' || *s == 'E') {
        t = s + 1;
        xneg = 0;
        if (*t == '+' || *t == '-')
            xneg = *t++ == '-';
        if (isdigit((Uchar)*t)) {
            for (x = 0; isdigit((Uchar)*t); t++)
                if (x < 100000000)
                    x = x * 10 + (*t - '0');
            e += xneg ? -x : x;
            s = t;
        }
    }
    if (end)
        *end = (char *)s;
    if (lost) {                       /* stands for all the lost digits */
        d[n++] = '1';
        e--;
    }
    while (n > 0 && d[n - 1] == '0') {
        n--;
        e++;
    }
    if (n == 0)
        return neg ? -0.0L : 0.0L;
    if (n <= 15 && e >= -22 && e <= 22 && bits == 53) {
        /* both operands are exact, so one operation rounds correctly */
        m = 0;
        for (x = 0; x < n; x++)
            m = m * 10 + (Ulong)(d[x] - '0');
        r = (double)m;
        r = e < 0 ? r / pow10[-e] : r * pow10[e];
        return neg ? -r : r;
    }
    if (e > 20000)
        e = 20000;
    if (e < -40000)
        e = -40000;
    v = convert(d, n, (int)e, bits);
    return neg ? -v : v;
}

double strtod(const char *s, char **end)
{
    return (double)__parse_float(s, end, 53);
}

double atof(const char *s)
{
    return strtod(s, NULL);
}
