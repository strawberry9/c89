/* util.c - memory, buffers, interned names, diagnostics */
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include "cc.h"

int error_count;
int opt_warn = 1;

/* Everything lives until exit, so a bump allocator is all we need. */
void *xalloc(size_t n)
{
    static char *cur;
    static size_t left;
    char *p;

    n = (n + 15) / 16 * 16;
    if (n > 65536) {
        p = calloc(1, n);
        if (!p)
            die("out of memory");
        return p;
    }
    if (n > left) {
        left = (size_t)1 << 20;
        cur = calloc(1, left);
        if (!cur)
            die("out of memory");
    }
    p = cur;
    cur += n;
    left -= n;
    return p;
}

void buf_put(Buf *b, const char *s, size_t n)
{
    if (b->len + n + 1 > b->cap) {
        b->cap = (b->len + n + 1) * 2;
        if (b->cap < 64)
            b->cap = 64;
        b->p = b->p ? realloc(b->p, b->cap) : malloc(b->cap);
        if (!b->p)
            die("out of memory");
    }
    memcpy(b->p + b->len, s, n);
    b->len += n;
    b->p[b->len] = 0;
}

void buf_putc(Buf *b, int c)
{
    char ch;

    ch = (char)c;
    buf_put(b, &ch, 1);
}

void buf_puts(Buf *b, const char *s)
{
    buf_put(b, s, strlen(s));
}

#define NHASH 8192
static Name *names[NHASH];

Name *intern(const char *s, size_t n)
{
    unsigned h = 2166136261U;
    size_t i;
    Name *p;

    for (i = 0; i < n; i++)
        h = (h ^ (unsigned char)s[i]) * 16777619U;
    for (p = names[h % NHASH]; p; p = p->next)
        if (p->hash == h && p->len == (int)n && memcmp(p->s, s, n) == 0)
            return p;
    p = xalloc(sizeof *p);
    p->s = xalloc(n + 1);
    memcpy(p->s, s, n);
    p->len = (int)n;
    p->hash = h;
    p->next = names[h % NHASH];
    names[h % NHASH] = p;
    return p;
}

Name *intern_str(const char *s)
{
    return intern(s, strlen(s));
}

/* Forget all macros and symbols before the next translation unit. */
void reset_names(void)
{
    int i;
    Name *p;

    for (i = 0; i < NHASH; i++)
        for (p = names[i]; p; p = p->next) {
            p->macro = NULL;
            p->ident = NULL;
            p->tag = NULL;
            p->linked = NULL;
        }
}

static void report(const Token *t, const char *kind, const char *fmt,
                   va_list ap)
{
    fflush(stdout);
    if (t && t->file)
        fprintf(stderr, "%s:%d: ", t->file, t->line);
    else
        fprintf(stderr, "c89: ");
    fprintf(stderr, "%s: ", kind);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
}

void error_at(const Token *t, const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    report(t, "error", fmt, ap);
    va_end(ap);
    if (++error_count >= 20)
        die("too many errors");
}

void fatal_at(const Token *t, const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    report(t, "error", fmt, ap);
    va_end(ap);
    exit(EXIT_FAILURE);
}

void warn_at(const Token *t, const char *fmt, ...)
{
    va_list ap;

    if (!opt_warn)
        return;
    va_start(ap, fmt);
    report(t, "warning", fmt, ap);
    va_end(ap);
}

void die(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    report(NULL, "fatal", fmt, ap);
    va_end(ap);
    exit(EXIT_FAILURE);
}
