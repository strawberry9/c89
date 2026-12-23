/* printf.c - formatted output */
#include <ctype.h>
#include <limits.h>
#include <string.h>
#include "internal.h"

enum { MINUS = 1, PLUS = 2, SPACE = 4, SHARP = 8, ZERO = 16 };

typedef struct Out {
    File *f;
    long count;
    int failed;
} Out;

typedef struct Spec {
    int flags, width, prec;   /* prec is -1 if absent */
    int size, conv;           /* size: 0, 'h', 'l' or 'L' */
} Spec;

static void put(Out *o, const char *s, size_t n)
{
    File *f;

    if (n == 0)
        return;
    f = o->f;
    if ((f->flags & F_STR)
        || ((f->flags & F_WR) && f->mode == _IOFBF
            && n <= (size_t)(f->end - f->pos))) {
        memcpy(f->pos, s, n);
        f->pos += n;
    } else if (__write_bytes(f, s, n) != n) {
        o->failed = 1;
    }
    o->count += (long)n;
}

static void pad(Out *o, int c, long n)
{
    char s[64];

    if (n <= 0)
        return;
    memset(s, c, sizeof s);
    for (; n > (long)sizeof s; n -= (long)sizeof s)
        put(o, s, sizeof s);
    put(o, s, (size_t)n);
}

/* Print prefix, zeros and body, justified in the field. */
static void field(Out *o, const Spec *sp, const char *prefix, long zeros,
                  const char *body, size_t n)
{
    long fill;
    size_t k;

    k = *prefix ? strlen(prefix) : 0;
    fill = sp->width - (long)k - zeros - (long)n;
    if (!(sp->flags & MINUS))
        pad(o, ' ', fill);
    put(o, prefix, k);
    pad(o, '0', zeros);
    put(o, body, n);
    if (sp->flags & MINUS)
        pad(o, ' ', fill);
}

static const char *sign_of(int neg, int flags)
{
    return neg ? "-" : flags & PLUS ? "+" : flags & SPACE ? " " : "";
}

/* Write the digits of v so that they end at p; returns their start. */
static char *decimal(char *p, Ulong v)
{
    static const char pairs[] =
        "00010203040506070809101112131415161718192021222324"
        "25262728293031323334353637383940414243444546474849"
        "50515253545556575859606162636465666768697071727374"
        "75767778798081828384858687888990919293949596979899";
    const char *q;
    unsigned u;

    while (v > UINT_MAX) {
        q = pairs + v % 100 * 2;
        v /= 100;
        *--p = q[1];
        *--p = q[0];
    }
    for (u = (unsigned)v; u >= 100; u /= 100) {
        q = pairs + u % 100 * 2;
        *--p = q[1];
        *--p = q[0];
    }
    if (u >= 10) {
        *--p = (char)('0' + u % 10);
        u /= 10;
    }
    if (u)
        *--p = (char)('0' + u);
    return p;
}

static void integer(Out *o, const Spec *sp, Ulong v, int neg)
{
    enum { ROOM = 40 };               /* for padding, besides the digits */
    char s[ROOM + 32], *p, *end;
    const char *digits, *prefix;
    int shift;
    long n, k, zeros;

    prefix = "";
    end = p = s + sizeof s;
    if (sp->conv == 'd' || sp->conv == 'u') {
        p = decimal(p, v);
        if (sp->conv == 'd')
            prefix = sign_of(neg, sp->flags);
    } else {
        shift = sp->conv == 'o' ? 3 : 4;
        digits = sp->conv == 'X' ? "0123456789ABCDEF" : "0123456789abcdef";
        if (sp->conv == 'p')
            prefix = sign_of(neg, sp->flags);
        if (shift == 4 && v && ((sp->flags & SHARP) || sp->conv == 'p'))
            prefix = sp->conv == 'X' ? "0X" : "0x";
        for (; v; v >>= shift)
            *--p = digits[v & ((1 << shift) - 1)];
    }
    n = end - p;
    k = !prefix[0] ? 0 : prefix[1] ? 2 : 1;
    zeros = (sp->prec < 0 ? 1 : sp->prec) - n;
    if (sp->conv == 'o' && (sp->flags & SHARP) && zeros <= 0)
        zeros = 1;
    if (sp->prec < 0 && (sp->flags & (ZERO | MINUS)) == ZERO
        && zeros < sp->width - k - n)
        zeros = sp->width - k - n;
    if (zeros < 0)
        zeros = 0;
    if (sp->width <= n && zeros + k == 0) {
        put(o, p, (size_t)n);
        return;
    }
    if (zeros + k > ROOM || sp->width > ROOM || (sp->flags & MINUS)) {
        field(o, sp, prefix, zeros, p, (size_t)n);
        return;
    }
    /* it all fits in front of the digits */
    while (zeros-- > 0)
        *--p = '0';
    if (k == 2)
        *--p = prefix[1];
    if (k)
        *--p = prefix[0];
    while (end - p < sp->width)
        *--p = ' ';
    put(o, p, (size_t)(end - p));
}

/* Round to `keep` digits, half to even; d holds all digits exactly. */
static int round_digits(char *d, int n, long keep, int *exp)
{
    int up, i;

    if (keep >= n)
        return n;
    if (keep < 0)
        return 0;
    up = d[keep] > '5'
        || (d[keep] == '5'
            && (n > keep + 1 || (keep > 0 && (d[keep - 1] & 1))));
    n = (int)keep;
    if (up) {
        for (i = n - 1; i >= 0 && d[i] == '9'; i--)
            ;
        if (i < 0) {
            d[0] = '1';
            ++*exp;
            return 1;
        }
        d[i]++;
        n = i + 1;
    }
    while (n > 0 && d[n - 1] == '0')
        n--;
    return n;
}

/* Digits for the places 10^from down to 10^to. */
static void places(Out *o, const char *d, int n, int exp, long from,
                   long to)
{
    long first, last;

    if (from < to)
        return;
    if (from > exp) {                 /* zeros before the first digit */
        first = exp > to - 1 ? exp : to - 1;
        pad(o, '0', from - first);
        from = first;
    }
    if (from < to)
        return;
    first = exp - from;
    last = exp - to + 1;              /* one past */
    if (first < n)
        put(o, d + first, (size_t)((last < n ? last : n) - first));
    if (last > n)
        pad(o, '0', last - (first > n ? first : n));
}

static void floating(Out *o, Spec *sp, long double v)
{
    char d[MAX_DIGITS];
    char tail[16];
    const char *prefix;
    int n, exp, conv, neg, style, x, i;
    long prec, len, fill;
    Ulong m;
    unsigned short se;

    memcpy(&se, (char *)&v + 8, 2);
    neg = se >> 15;
    prefix = sign_of(neg, sp->flags);
    conv = tolower(sp->conv);
    if ((se & 0x7fff) == 0x7fff) {
        memcpy(&m, &v, 8);
        field(o, sp, prefix, 0,
              m << 1 ? isupper(sp->conv) ? "NAN" : "nan"
              : isupper(sp->conv) ? "INF" : "inf", 3);
        return;
    }
    prec = sp->prec < 0 ? 6 : sp->prec;
    n = __digits(neg ? -v : v, d, &exp);
    style = conv;
    if (conv == 'g') {
        if (prec == 0)
            prec = 1;
        n = round_digits(d, n, prec, &exp);
        if (exp < -4 || exp >= prec) {
            style = 'e';
            prec--;
        } else {
            style = 'f';
            prec -= 1 + exp;
        }
        if (!(sp->flags & SHARP)) {   /* drop trailing zeros */
            len = style == 'e' ? n - 1 : (long)n - 1 - exp;
            if (len < 0)
                len = 0;
            if (prec > len)
                prec = len;
        }
    } else if (conv == 'e') {
        n = round_digits(d, n, prec + 1, &exp);
    } else {
        n = round_digits(d, n, exp + 1 + prec, &exp);
    }
    if (n == 0)
        exp = 0;
    tail[0] = 0;
    if (style == 'e') {
        x = exp < 0 ? -exp : exp;
        i = 0;
        tail[i++] = isupper(sp->conv) ? 'E' : 'e';
        tail[i++] = exp < 0 ? '-' : '+';
        if (x >= 1000)
            tail[i++] = (char)('0' + x / 1000);
        if (x >= 100)
            tail[i++] = (char)('0' + x / 100 % 10);
        tail[i++] = (char)('0' + x / 10 % 10);
        tail[i++] = (char)('0' + x % 10);
        tail[i] = 0;
        len = 1;
    } else {
        len = exp > 0 ? exp + 1 : 1;
    }
    x = prec > 0 || (sp->flags & SHARP);
    len += prec + x + (long)strlen(tail);
    fill = sp->width - len - (long)strlen(prefix);
    if (!(sp->flags & (MINUS | ZERO)))
        pad(o, ' ', fill);
    put(o, prefix, strlen(prefix));
    if ((sp->flags & (MINUS | ZERO)) == ZERO)
        pad(o, '0', fill);
    if (style == 'e') {
        places(o, d, n, exp, exp, exp);
        if (x)
            put(o, ".", 1);
        places(o, d, n, exp, (long)exp - 1, exp - prec);
        put(o, tail, strlen(tail));
    } else {
        places(o, d, n, exp, exp > 0 ? exp : 0, 0);
        if (x)
            put(o, ".", 1);
        places(o, d, n, exp, -1, -prec);
    }
    if (sp->flags & MINUS)
        pad(o, ' ', fill);
}

static int number(const char **fmt)
{
    int n;

    for (n = 0; **fmt >= '0' && **fmt <= '9'; ++*fmt)
        if (n < INT_MAX / 10)
            n = n * 10 + (**fmt - '0');
    return n;
}

static void store_count(const Spec *sp, void *p, long n)
{
    if (sp->size == 'h')
        *(short *)p = (short)n;
    else if (sp->size == 'l')
        *(long *)p = n;
    else
        *(int *)p = (int)n;
}

static void format(Out *o, const char *fmt, va_list ap)
{
    const char *p, *s;
    Spec sp;
    long v;
    Ulong u;
    char c;
    size_t n;

    for (;;) {
        for (p = fmt; *fmt && *fmt != '%'; fmt++)
            ;
        put(o, p, (size_t)(fmt - p));
        if (!*fmt)
            return;
        fmt++;
        sp.flags = 0;
        for (; *fmt <= '0'; fmt++) {  /* all the flags are below '1' */
            if (*fmt == '-')
                sp.flags |= MINUS;
            else if (*fmt == '+')
                sp.flags |= PLUS;
            else if (*fmt == ' ')
                sp.flags |= SPACE;
            else if (*fmt == '#')
                sp.flags |= SHARP;
            else if (*fmt == '0')
                sp.flags |= ZERO;
            else
                break;
        }
        if (*fmt == '*') {
            fmt++;
            sp.width = va_arg(ap, int);
            if (sp.width < 0) {
                sp.flags |= MINUS;
                sp.width = -sp.width;
            }
        } else {
            sp.width = number(&fmt);
        }
        sp.prec = -1;
        if (*fmt == '.') {
            fmt++;
            if (*fmt == '*') {
                fmt++;
                sp.prec = va_arg(ap, int);
            } else {
                sp.prec = number(&fmt);
            }
        }
        sp.size = 0;
        if (*fmt == 'h' || *fmt == 'l' || *fmt == 'L')
            sp.size = *fmt++;
        sp.conv = *fmt;
        if (!*fmt)
            return;
        fmt++;
        switch (sp.conv) {
        case 'd':
        case 'i':
            sp.conv = 'd';
            v = sp.size == 'l' ? va_arg(ap, long) : va_arg(ap, int);
            if (sp.size == 'h')
                v = (short)v;
            integer(o, &sp, v < 0 ? -(Ulong)v : (Ulong)v, v < 0);
            break;
        case 'o': case 'u': case 'x': case 'X':
            u = sp.size == 'l' ? va_arg(ap, Ulong) : va_arg(ap, unsigned);
            if (sp.size == 'h')
                u = (unsigned short)u;
            integer(o, &sp, u, 0);
            break;
        case 'p':
            u = (Ulong)va_arg(ap, void *);
            if (u)
                integer(o, &sp, u, 0);
            else
                field(o, &sp, "", 0, "(nil)", 5);
            break;
        case 'c':
            c = (char)va_arg(ap, int);
            field(o, &sp, "", 0, &c, 1);
            break;
        case 's':
            s = va_arg(ap, const char *);
            if (!s)
                s = "(null)";
            if (sp.prec < 0)
                n = strlen(s);
            else
                for (n = 0; n < (size_t)sp.prec && s[n]; n++)
                    ;
            field(o, &sp, "", 0, s, n);
            break;
        case 'n':
            store_count(&sp, va_arg(ap, void *), o->count);
            break;
        case 'e': case 'E': case 'f': case 'g': case 'G':
            floating(o, &sp, sp.size == 'L' ? va_arg(ap, long double)
                     : va_arg(ap, double));
            break;
        case '%':
            put(o, "%", 1);
            break;
        default:                      /* undefined: show it as it is */
            put(o, p + (size_t)(fmt - p) - 1, 1);
        }
    }
}

int vfprintf(FILE *fp, const char *fmt, va_list ap)
{
    Out o;
    File *f;
    Uchar temp[512];

    f = (File *)fp;
    o.f = f;
    o.count = 0;
    o.failed = 0;
    if (f->mode == _IONBF && !(f->flags & F_STR)) {
        /* lend it a buffer, to write the result in one piece */
        if (f->flags & (F_RD | F_WR))
            __flush(f);
        f->flags &= ~F_WR;
        f->mode = _IOFBF;
        f->buf = temp;
        f->size = sizeof temp;
        format(&o, fmt, ap);
        if ((f->flags & F_WR) && __flush(f) != 0)
            o.failed = 1;
        f->flags &= ~F_WR;
        f->mode = _IONBF;
        f->buf = f->pos = f->end = NULL;
        f->size = 0;
    } else {
        format(&o, fmt, ap);
    }
    return o.failed || o.count > INT_MAX ? -1 : (int)o.count;
}

int vsprintf(char *s, const char *fmt, va_list ap)
{
    File f;
    int n;

    f.flags = F_STR;                  /* nothing looks at the rest */
    f.mode = _IOFBF;
    f.pos = (Uchar *)s;
    n = vfprintf((FILE *)&f, fmt, ap);
    *f.pos = 0;
    return n;
}

int vprintf(const char *fmt, va_list ap)
{
    return vfprintf(stdout, fmt, ap);
}

int fprintf(FILE *fp, const char *fmt, ...)
{
    va_list ap;
    int n;

    va_start(ap, fmt);
    n = vfprintf(fp, fmt, ap);
    va_end(ap);
    return n;
}

int printf(const char *fmt, ...)
{
    va_list ap;
    int n;

    va_start(ap, fmt);
    n = vfprintf(stdout, fmt, ap);
    va_end(ap);
    return n;
}

int sprintf(char *s, const char *fmt, ...)
{
    va_list ap;
    int n;

    va_start(ap, fmt);
    n = vsprintf(s, fmt, ap);
    va_end(ap);
    return n;
}
