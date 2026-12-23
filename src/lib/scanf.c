/* scanf.c - formatted input */
#include <ctype.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include "internal.h"

enum { MAX_TOKEN = 4096 };

typedef struct In {
    File *f;
    long count;               /* characters consumed */
    long left;                /* of the field width */
} In;

static int next(In *in)
{
    int c;

    c = __getc(in->f);
    if (c != EOF)
        in->count++;
    return c;
}

static void back(In *in, int c)
{
    if (c != EOF) {
        in->count--;
        __ungetc(c, in->f);
    }
}

static int skip_space(In *in)
{
    int c;

    do
        c = next(in);
    while (isspace(c));
    back(in, c);
    return c;
}

/* Append the next character to the token if it is in `set`. */
static int take(In *in, const char *set, char *token, int *n)
{
    int c;

    if (in->left <= 0)
        return 0;
    c = next(in);
    if (c == EOF || c == 0 || !strchr(set, c)) {
        back(in, c);
        return 0;
    }
    in->left--;
    if (*n < MAX_TOKEN - 1)
        token[(*n)++] = (char)c;
    return 1;
}

/* Read the longest prefix of an integer constant; 0 if there is none. */
static int scan_int(In *in, char *token, int base)
{
    static const char digits[] = "0123456789abcdefABCDEF";
    char set[32];
    int n, any;

    n = any = 0;
    take(in, "+-", token, &n);
    if ((base == 0 || base == 16) && take(in, "0", token, &n)) {
        any = 1;
        if (take(in, "xX", token, &n)) {
            base = 16;
            any = 0;
        } else if (base == 0) {
            base = 8;
        }
    }
    if (base == 0)
        base = 10;
    strcpy(set, digits);
    if (base < 16)
        set[base] = 0;
    while (take(in, set, token, &n))
        any = 1;
    token[n] = 0;
    return any;
}

static int scan_float(In *in, char *token)
{
    static const char digits[] = "0123456789";
    int n, any;

    n = any = 0;
    take(in, "+-", token, &n);
    while (take(in, digits, token, &n))
        any = 1;
    if (take(in, ".", token, &n))
        while (take(in, digits, token, &n))
            any = 1;
    if (any && take(in, "eE", token, &n)) {
        any = 0;                      /* "1e" is not a number */
        take(in, "+-", token, &n);
        while (take(in, digits, token, &n))
            any = 1;
    }
    token[n] = 0;
    return any;
}

/* Parse the scanset after '['; returns what follows the ']'. */
static const char *scanset(const char *fmt, char *member)
{
    int not, c, last;

    not = *fmt == '^';
    if (not)
        fmt++;
    memset(member, not, 256);
    last = -1;
    do {                              /* a leading ']' is ordinary */
        c = (Uchar)*fmt;
        if (!c)
            return fmt;
        if (c == '-' && last >= 0 && fmt[1] && fmt[1] != ']') {
            c = (Uchar)*++fmt;
            for (; last <= c; last++)
                member[last] = (char)!not;
            last = -1;
        } else {
            member[c] = (char)!not;
            last = c;
        }
        fmt++;
    } while (*fmt != ']');
    return fmt + 1;
}

static void store_int(void *p, int size, Ulong v)
{
    if (size == 'h')
        *(short *)p = (short)v;
    else if (size == 'l')
        *(long *)p = (long)v;
    else
        *(int *)p = (int)v;
}

static int scan(File *f, const char *fmt, va_list ap)
{
    In in;
    int done, c, width, skip, size, conv, base, neg, over, any;
    char token[MAX_TOKEN], member[256], *s;
    Ulong v;
    long double x;

    in.f = f;
    in.count = 0;
    done = 0;
    for (; *fmt; fmt++) {
        if (isspace((Uchar)*fmt)) {
            skip_space(&in);
            continue;
        }
        if (*fmt != '%') {
            c = next(&in);
            if (c != (Uchar)*fmt) {
                back(&in, c);
                return c == EOF && !done ? EOF : done;
            }
            continue;
        }
        fmt++;
        skip = *fmt == '*';
        if (skip)
            fmt++;
        width = 0;
        for (; isdigit((Uchar)*fmt); fmt++)
            if (width < INT_MAX / 10)
                width = width * 10 + (*fmt - '0');
        size = 0;
        if (*fmt == 'h' || *fmt == 'l' || *fmt == 'L')
            size = *fmt++;
        conv = *fmt;
        if (!conv)
            return done;
        if (conv == 'n') {
            if (!skip)
                store_int(va_arg(ap, void *), size, (Ulong)in.count);
            continue;
        }
        if (conv != 'c' && conv != '[')
            c = skip_space(&in);
        else {
            c = next(&in);
            back(&in, c);
        }
        if (conv == '%') {
            c = next(&in);
            if (c != '%') {
                back(&in, c);
                return c == EOF && !done ? EOF : done;
            }
            continue;
        }
        if (c == EOF)
            return done ? done : EOF;
        in.left = width ? width : conv == 'c' ? 1 : LONG_MAX;
        base = 10;
        switch (conv) {
        case 'i': base = 0; goto integer;
        case 'o': base = 8; goto integer;
        case 'x': case 'X': case 'p': base = 16; goto integer;
        case 'd': case 'u':
        integer:
            if (conv == 'p' && c == '(') {     /* what printf makes */
                any = 0;
                while (in.left > 0 && any < 5
                       && take(&in, "(nil)", token, &any))
                    ;
                if (any != 5 || memcmp(token, "(nil)", 5) != 0)
                    return done;
                v = 0;
                over = neg = 0;
            } else {
                if (!scan_int(&in, token, base))
                    return done;
                v = __parse_int(token, NULL, base, &neg, &over);
            }
            if (conv == 'd' || conv == 'i') {
                if (over || v > (Ulong)LONG_MAX + (Ulong)neg)
                    v = (Ulong)LONG_MAX + (Ulong)neg;
                if (neg)
                    v = -v;
            } else if (over) {
                v = ULONG_MAX;
            } else if (neg) {
                v = -v;
            }
            if (!skip)
                store_int(va_arg(ap, void *), conv == 'p' ? 'l' : size, v);
            break;
        case 'e': case 'E': case 'f': case 'g': case 'G':
            if (!scan_float(&in, token))
                return done;
            x = __parse_float(token, NULL, size == 'L' ? 64
                              : size == 'l' ? 53 : 24);
            if (skip)
                break;
            if (size == 'L')
                *va_arg(ap, long double *) = x;
            else if (size == 'l')
                *va_arg(ap, double *) = (double)x;
            else
                *va_arg(ap, float *) = (float)x;
            break;
        case 's':
        case 'c':
        case '[':
            if (conv == '[')
                fmt = scanset(fmt + 1, member) - 1;
            s = skip ? NULL : va_arg(ap, char *);
            any = 0;
            while (in.left > 0 && (c = next(&in)) != EOF) {
                if (conv == 's' ? isspace(c) : conv == '[' && !member[c]) {
                    back(&in, c);
                    break;
                }
                in.left--;
                any = 1;
                if (s)
                    *s++ = (char)c;
            }
            if (!any || (conv == 'c' && in.left > 0))
                return done;
            if (s && conv != 'c')
                *s = 0;
            break;
        default:
            return done;
        }
        if (!skip)
            done++;
    }
    return done;
}

int fscanf(FILE *fp, const char *fmt, ...)
{
    va_list ap;
    int n;

    va_start(ap, fmt);
    n = scan((File *)fp, fmt, ap);
    va_end(ap);
    return n;
}

int scanf(const char *fmt, ...)
{
    va_list ap;
    int n;

    va_start(ap, fmt);
    n = scan((File *)stdin, fmt, ap);
    va_end(ap);
    return n;
}

int sscanf(const char *s, const char *fmt, ...)
{
    va_list ap;
    File f;
    int n;

    memset(&f, 0, sizeof f);
    f.flags = F_STR | F_READ;
    f.pos = (Uchar *)s;
    f.end = f.pos + strlen(s);
    va_start(ap, fmt);
    n = scan(&f, fmt, ap);
    va_end(ap);
    return n;
}
