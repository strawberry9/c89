/* A backtracking regular expression matcher compiled to a tree. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

enum kind { CHAR, ANY, SET, CAT, ALT, STAR, PLUS, OPT, GROUP, BOL, EOL, EMPTY };
struct re {
    enum kind kind;
    union {
        int ch;
        struct { struct re *a, *b; } sub;
        struct { unsigned char bits[32]; int negate; } set;
    } u;
};
typedef struct cont { int (*fn)(const char *, struct cont *); struct re *re; struct cont *next; const char *start; } Cont;

static struct re pool[200], *freep;
static const char *pat, *text_start, *match_end;

static struct re *node(enum kind k, struct re *a, struct re *b)
{
    struct re *r = freep++;
    r->kind = k;
    r->u.sub.a = a;
    r->u.sub.b = b;
    return r;
}

static struct re *alt(void);

static struct re *atom(void)
{
    struct re *r;
    int c = *pat++;
    switch (c) {
    case '.': return node(ANY, 0, 0);
    case '^': return node(BOL, 0, 0);
    case '$': return node(EOL, 0, 0);
    case '(':
        r = alt();
        if (*pat == ')') pat++;
        return node(GROUP, r, 0);
    case '[': {
        r = node(SET, 0, 0);
        memset(r->u.set.bits, 0, sizeof r->u.set.bits);
        r->u.set.negate = *pat == '^' ? pat++, 1 : 0;
        do {
            int lo = (unsigned char)*pat++, hi = lo;
            if (*pat == '-' && pat[1] != ']') { hi = (unsigned char)pat[1]; pat += 2; }
            for (; lo <= hi; lo++) r->u.set.bits[lo >> 3] |= 1 << (lo & 7);
        } while (*pat && *pat != ']');
        if (*pat) pat++;
        return r;
    }
    case '\\': c = *pat++; /* fall through */
    default: r = node(CHAR, 0, 0); r->u.ch = c; return r;
    }
}

static struct re *repeat(void)
{
    struct re *r = atom();
    for (;; pat++)
        if (*pat == '*') r = node(STAR, r, 0);
        else if (*pat == '+') r = node(PLUS, r, 0);
        else if (*pat == '?') r = node(OPT, r, 0);
        else return r;
}

static struct re *cat(void)
{
    struct re *r;
    if (!*pat || *pat == '|' || *pat == ')') return node(EMPTY, 0, 0);
    r = repeat();
    return *pat && *pat != '|' && *pat != ')' ? node(CAT, r, cat()) : r;
}

static struct re *alt(void) { struct re *r = cat(); if (*pat != '|') return r; pat++; return node(ALT, r, alt()); }

static int match(struct re *, const char *, Cont *);
static int then(const char *s, Cont *k) { return match(k->re, s, k->next); }
static int loop(const char *s, Cont *k)
{
    Cont again;
    if (s == k->start) return 0;
    again = *k;
    again.start = s;
    return match(k->re->u.sub.a, s, &again) || k->next->fn(s, k->next);
}
static int done(const char *s, Cont *k) { (void)k; match_end = s; return 1; }

static int match(struct re *r, const char *s, Cont *k)
{
    Cont c;
    c.next = k;
    c.start = 0;
    switch (r->kind) {
    case CHAR: return *s == r->u.ch && k->fn(s + 1, k);
    case ANY: return *s && (*k->fn)(s + 1, k);
    case SET: return *s && !(r->u.set.bits[*(unsigned char *)s >> 3] >> (*s & 7) & 1) == r->u.set.negate && k->fn(s + 1, k);
    case CAT: c.fn = then; c.re = r->u.sub.b; return match(r->u.sub.a, s, &c);
    case ALT: return match(r->u.sub.a, s, k) || match(r->u.sub.b, s, k);
    case OPT: return match(r->u.sub.a, s, k) || k->fn(s, k);
    case GROUP: return match(r->u.sub.a, s, k);
    case STAR: case PLUS:
        c.fn = loop; c.re = r; c.start = s;
        if (match(r->u.sub.a, s, &c)) return 1;
        return r->kind == STAR && k->fn(s, k);
    case BOL: return s == text_start && k->fn(s, k);
    case EOL: return !*s && k->fn(s, k);
    case EMPTY: return k->fn(s, k);
    }
    return 0;
}

static void test(const char *p, const char *s)
{
    struct re *r;
    static Cont end = { done };
    const char *q = s;
    freep = pool;
    pat = p;
    r = alt();
    text_start = s;
    printf("%-22s %-18s ", p, s);
    do if (match(r, q, &end)) { printf("[%.*s]<%.*s>%s\n", (int)(q - s), s, (int)(match_end - q), q, match_end); return; } while (*q++);
    puts("no match");
}

int main(void)
{
    test("abc", "xxabcxx"); test("a.c", "xac abc"); test("a*b", "aaab"); test("^a*$", "aaaa"); test("^a*$", "aaba"); test("(ab)+c", "xababcab");
    test("[a-c]+", "xyzabcabd"); test("[^0-9 ]+", "12 word 3"); test("colou?r", "a color"); test("cat|dog|bird", "hotdog"); test("(a|b)*abb", "ababbabb!"); test("x*", "aaa");
    test("[0-9]+\\.[0-9]*", "pi 3.14159"); test("(a*)*b", "aaaaaaaaaac"); test("^(.+)-(.+)$", "left-mid-right"); test("a?a?a?aaa", "aaa"); test("[]x]+", "a]x]b"); test("(|a)b", "ab"); test("$", "end"); test("\\*+", "2**3");
    return 0;
}
