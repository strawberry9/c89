/* Bit-field storage, sign, assignment operators and layout. */
#include <stdio.h>
#include <string.h>
struct a { unsigned u1 : 1, u3 : 3; int s4 : 4; unsigned u24 : 24; int s32 : 32; unsigned u31 : 31; } a;
struct b { char c; int x : 5; int : 3; int y : 9; int : 0; int z : 2; short s; int w : 16; };
struct c { unsigned a : 20, b : 20, c : 12; };
struct d { int : 0; char c; int x : 7; };
struct e { char c; int : 0; char d; };
struct f { short s; unsigned b : 17; };
struct g { long l; int b : 1; };
union u { unsigned lo : 4; int s : 6; unsigned all; };
struct h { const unsigned k : 4; volatile int v : 5; } h = { 9, -3 };
static void dump(const void *p, int n)
{
    const unsigned char *q = p;
    while (n--) printf("%02x", *q++);
    putchar('\n');
}
struct pos { char c; struct { int n : 3; } in; int m : 3; } ;
static struct a init = { 1, 5, -3, 0xabcdef, -5, 0x7fffffff };
static unsigned ret3(struct a *p) { return p->u3; }
int main(void)
{
    struct b b; struct c c; union u u; struct d d; struct f f; int i, r;
    printf("%d %d %d %d %d %d %d %d %d\n", (int)sizeof(struct a), (int)sizeof(struct b), (int)sizeof(struct c),
        (int)sizeof(struct d), (int)sizeof(struct e), (int)sizeof(struct f), (int)sizeof(struct g), (int)sizeof u, (int)sizeof(struct pos));
    memset(&a, 0, sizeof a);
    a.u1 = 1; a.u3 = 5; a.s4 = -3; a.u24 = 0xabcdef; a.s32 = -5; a.u31 = 0x7fffffff;
    dump(&a, sizeof a); 
    printf("%d %d %d %x %d %x\n", a.u1, a.u3, a.s4, a.u24, a.s32, a.u31);
    printf("%d\n", ret3(&init) == a.u3 && init.s4 == a.s4 && init.u24 == a.u24 && init.s32 == a.s32 && init.u31 == a.u31);
    /* truncation; the value of the assignment is the stored value */
    r = (a.u3 = 13); printf("%d %d\n", r, a.u3);
    r = (a.s4 = 9); printf("%d %d\n", r, a.s4);
    a.u1 = 0; a.u1--; printf("%d\n", a.u1); a.u1++; printf("%d\n", a.u1);
    a.u3 = 7; r = a.u3++; printf("%d %d\n", r, a.u3); r = --a.u3; printf("%d %d\n", r, a.u3);
    a.s4 = 7; r = ++a.s4; printf("%d %d\n", r, a.s4); r = a.s4--; printf("%d %d\n", r, a.s4);
    a.u3 = 3; a.u3 += 6; printf("%d ", a.u3); a.u3 *= 5; printf("%d ", a.u3); a.u3 |= 2; printf("%d ", a.u3);
    a.u3 ^= 1; printf("%d ", a.u3); a.u3 <<= 1; printf("%d ", a.u3); a.u3 -= 7; printf("%d ", a.u3); a.u3 >>= 1; printf("%d\n", a.u3);
    a.s4 = -8; a.s4 >>= 1; printf("%d ", a.s4); a.s4 /= -2; printf("%d ", a.s4); a.s4 %= 2; printf("%d ", a.s4); a.s4 -= 5.5; printf("%d\n", a.s4);
    a.u24 += 0x700000; printf("%x\n", a.u24); a.s32 *= 3; printf("%d\n", a.s32); a.u31 += 1u; printf("%d\n", a.u31);
    printf("%d %d\n", a.u1, a.s4);
    memset(&b, 0, sizeof b); b.c = -1; b.x = -7; b.y = 200; b.z = 1; b.s = 0x1234; b.w = -2; dump(&b, sizeof b);
    printf("%d %d %d %d %d %d\n", b.c, b.x, b.y, b.z, b.s, b.w);
    memset(&c, 0, sizeof c); c.a = 0x12345; c.b = 0xabcde; c.c = 0xfff; dump(&c, sizeof c);
    c.b = 0; printf("%x %x %x\n", c.a, c.b, c.c);
    memset(&d, 0, sizeof d); d.c = 1; d.x = -1; dump(&d, sizeof d);
    memset(&f, 0, sizeof f); f.s = -1; f.b = 0x10001; dump(&f, sizeof f);
    u.all = 0; u.s = -1; printf("%u %u %d\n", u.all, u.lo, u.s); u.lo = 0; printf("%u %d\n", u.all, u.s);
    printf("%d %d\n", h.k, h.v); h.v += 2; printf("%d\n", h.v);
    a.u3 = 6;
    printf("%d %d %d\n", a.u3 - 7 < 0, ~a.u3, -a.u3);
    printf("%s\n", a.u3 ? a.u3 == 6 ? "six" : "other" : "zero");
    switch (a.u3) { case 6: puts("case 6"); break; default: puts("default"); }
    for (i = 0, a.u3 = 0; i < 20; i++) a.u3++;
    printf("%d\n", a.u3);
    a.u3 = a.s4 = a.u1 = 1; printf("%d %d %d\n", a.u3, a.s4, a.u1);
    { struct a t; struct a *p = &t; *p = a; p->u24 = p->u3 + p->s4; printf("%d %d\n", t.u24, a.u24 != 2); }
    { struct { unsigned f : 32; } w; w.f = 0xffffffffu; w.f++; printf("%u\n", w.f); }
    { struct { int f : 3; } arr[3]; for (i = 0; i < 3; i++) arr[i].f = i - 4; printf("%d %d %d\n", arr[0].f, arr[1].f, arr[2].f); }
    return 0;
}
