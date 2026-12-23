/* Structures passed to and returned from functions. */
#include <stdio.h>
#define I(e) printf("%s = %d\n", #e, (int)(e))
typedef struct { char c; } S1; typedef struct { short a, b, c; } S6; typedef struct { int x, y; } P; typedef struct { double re, im; } C; typedef struct { long n; double d; } M; typedef struct { float x, y, z; } V; typedef struct { long a, b, c; } B; typedef struct { char s[40]; int len; } T; typedef struct { long double l; } L; typedef union { long i; double d; } U; typedef struct { char c[5]; } O;
static S1 fs1(S1 a) { a.c++; return a; } static S6 fs6(S6 a, short k) { a.b = k; return a; } static P fp(P a, P b) { P r; r.x = a.x + b.x; r.y = a.y * b.y; return r; } static C fc(C a, C b) { C r; r.re = a.re * b.re - a.im * b.im; r.im = a.re * b.im + a.im * b.re; return r; } static M fm(int i, M a, double d) { a.n += i; a.d += d; return a; }
static V fv(V a, float s) { a.x *= s; a.y *= s; a.z *= s; return a; } static B fb(B a, B b) { B r; r.a = a.a + b.c; r.b = a.b + b.b; r.c = a.c + b.a; a.a = 0; return r; } static T ft(char c, int n) { T t; int i; for (i = 0; i < n; i++) t.s[i] = c; t.s[n] = 0; t.len = n; return t; } static L fl(L a) { a.l *= 2; return a; } static U fu(int d) { U u; if (d) u.d = 1.0; else u.i = 5; return u; } static O fo(O o) { char t = o.c[0]; o.c[0] = o.c[4]; o.c[4] = t; return o; }
static int many(int a, B b, int c, P p, double d, C z, T t, int e, int f, M m, int g, V v) { return a + b.a + b.b * 2 + b.c * 3 + c * 4 + p.x * 5 + p.y * 6 + (int)d * 7 + (int)z.re * 8 + (int)z.im * 9 + t.len * 10 + e * 11 + f * 12 + m.n * 13 + (int)m.d * 14 + g * 15 + (int)(v.x + v.y + v.z) * 16; }
static B rec(int n, B b) { B r; if (n == 0) return b; b.a++; b.b += n; r = rec(n - 1, b); r.c++; return r; } static P *pp(P *p) { p->x++; return p; } static P mk(int x, int y) { P p; p.x = x; p.y = y; return p; }
struct fn { P (*f)(P, P); B (*g)(int, B); };
int main(void)
{
    S1 s1 = { 'a' }; S6 s6 = { 1, 2, 3 }; P p = { 3, 4 }, q = { 5, 6 }; C c = { 1, 2 }, d = { 3, 4 }; M m = { 10, 0.5 }; V v = { 1, 2, 3 }; B b = { 1, 2, 3 }, b2 = { 10, 20, 30 }; L l = { 1.5L }; O o = { "abcd" }; struct fn fn; T t;
    s1 = fs1(fs1(s1)); I(s1.c); s6 = fs6(s6, 9); I(s6.a * 100 + s6.b * 10 + s6.c); p = fp(p, q); I(p.x); I(p.y); I(fp(p, fp(q, q)).y); c = fc(c, d); I(c.re); I(c.im); I(fc(c, c).im); m = fm(5, m, 2); I(m.n); I(m.d * 2); v = fv(v, 1.5f); I(v.x * 2); I(v.z * 2);
    b = fb(b, b2); I(b.a); I(b.b); I(b.c); I(fb(b, fb(b, b)).a); b = fb(b, b); I(b.a); t = ft('q', 12); puts(t.s); I(ft('z', 3).len); I(fl(fl(l)).l); I(fu(1).d); I(fu(0).i); o = fo(o); I(o.c[0]); I(o.c[4]);
    I(many(1, b2, 2, q, 3.5, d, t, 4, 5, m, 6, v)); b = rec(5, b2); I(b.a); I(b.b); I(b.c); I(pp(&p)->x); *pp(&p) = q; I(p.y); I(mk(7, 8).y); I((p = mk(1, 2)).x); fn.f = fp; fn.g = rec; I(fn.f(p, q).x); I((*fn.g)(2, b2).b); I((s1.c ? mk(1, 2) : p).y); I((fp(p, q), mk(4, 5)).x);
    fp(p, q); (void)ft('a', 1);
    return 0;
}
