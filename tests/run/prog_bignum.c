/* Arbitrary precision arithmetic: factorial, fibonacci, powers, pi digits, division. */
#include <stdio.h>
#include <string.h>
#define LIMBS 64
typedef unsigned int limb;
typedef struct { int n; limb d[LIMBS]; } Big;

static Big from(unsigned long v) { Big b; memset(&b, 0, sizeof b); while (v) { b.d[b.n++] = (limb)v; v >>= 32; } return b; }
static Big add(Big a, const Big *b)
{
    unsigned long c = 0; int i;
    for (i = 0; i < a.n || i < b->n || c; i++) { c += (unsigned long)a.d[i] + b->d[i]; a.d[i] = (limb)c; c >>= 32; }
    if (i > a.n) a.n = i;
    return a;
}
static Big mul(const Big *a, const Big *b)
{
    Big r = from(0); int i, j;
    for (i = 0; i < a->n; i++) {
        unsigned long c = 0;
        for (j = 0; j < b->n || c; j++) { c += r.d[i + j] + (unsigned long)a->d[i] * (j < b->n ? b->d[j] : 0); r.d[i + j] = c & 0xffffffffu; c >>= 32; }
        if (i + j > r.n) r.n = i + j;
    }
    while (r.n && !r.d[r.n - 1]) r.n--;
    return r;
}
static limb divsmall(Big *a, limb m)
{
    unsigned long r = 0; int i;
    for (i = a->n; i-- > 0; ) { r = r << 32 | a->d[i]; a->d[i] = r / m; r %= m; }
    while (a->n && a->d[a->n - 1] == 0) --a->n;
    return r;
}
static int cmp(const Big *a, const Big *b) { int i; if (a->n != b->n) return a->n < b->n ? -1 : 1; for (i = a->n - 1; i >= 0; i--) if (a->d[i] != b->d[i]) return a->d[i] < b->d[i] ? -1 : 1; return 0; }
static void show(Big b)
{
    char buf[LIMBS * 10 + 1], *p = buf + sizeof buf; int k;
    *--p = '\0';
    if (!b.n) *--p = '0';
    while (b.n) { limb r = divsmall(&b, 1000000000u); for (k = 0; k < 9 && (b.n || r); k++, r /= 10) *--p = '0' + r % 10; }
    puts(p);
}
static Big power(Big b, unsigned e) { Big r = from(1); for (; e; e >>= 1, b = mul(&b, &b)) if (e & 1) r = mul(&r, &b); return r; }
static void pi(int digits)
{
    int a[200], len = digits * 10 / 3 + 2, i, j, q, x, nines = 0, pre = 0, first = 1;
    for (i = 0; i < len; i++) a[i] = 2;
    for (j = 0; j <= digits; j++) {
        q = 0;
        for (i = len; i > 0; i--) { x = 10 * a[i - 1] + q * i; a[i - 1] = x % (2 * i - 1); q = x / (2 * i - 1); }
        a[0] = q % 10; q /= 10;
        if (q == 9) nines++;
        else if (q == 10) { printf("%d", pre + 1); for (; nines; nines--) putchar('0'); pre = 0; }
        else { if (!first) printf("%d", pre); first = 0; pre = q; for (; nines; nines--) putchar('9'); }
    }
    putchar('\n');
}
int main(void)
{
    Big f = from(1), a = from(0), b = from(1), t; unsigned i;
    for (i = 2; i <= 50; i++) { t = from(i); f = mul(&f, &t); }
    show(f);
    for (i = 0; i < 300; i++) { t = add(a, &b); a = b; b = t; }
    show(a); show(power(from(3), 200)); show(power(from(2), 512)); show(from(0)); show(from(18446744073709551615ul));
    for (i = 50; i > 1; i--) if (divsmall(&f, i)) puts("remainder!");
    show(f); t = from(1); printf("%d %d %d\n", cmp(&f, &t), cmp(&a, &b), cmp(&b, &a)); pi(50);
    return 0;
}
