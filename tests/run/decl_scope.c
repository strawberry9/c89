/* Scopes: block, prototype, tag, label; name spaces; typedef hiding. */
#include <stdio.h>
#define I(e) printf("%s = %d\n", #e, (int)(e))
typedef int T; typedef struct T { T T; } TT;     /* tag, member and typedef T */
int x = 1; struct x { int x; } sx = { 2 }; enum y { y0 = 10, y1 };
typedef char C; typedef long L;
static int f(T T) { return T + 1; }              /* parameter hides the typedef */
static int g(int a, T b) { { int a = 5; b += a; } return a + b; }
static int proto(int proto, struct x *p);
static int proto(int a, struct x *p) { return a + p->x; }
static int shadow(int x) { int r = x; { int x = r + 1; { int x = 100; r += x; } r += x; } return r + x; }
static int labels(int n)
{
    struct n { int n; } s; s.n = n;
    goto n;                                      /* label, tag, member and object n */
    s.n = 0;
n:  return s.n + n;
}
static int tags(void)
{
    struct x v = { 7 }; int r = v.x;
    { struct x { char a, b; } w; w.a = 1; w.b = 2; r = r * 10 + sizeof w + w.a + w.b; }
    { struct x; struct p { struct x *q; } p; struct x { double d; } z; z.d = 3; p.q = &z; r = r * 10 + (int)p.q->d + sizeof(struct x); }
    { enum x { y0 = 3, y1 = y0 + 1 }; r = r * 10 + y0 + y1; }
    return r * 10 + y0 + (int)sizeof(struct x);
}
static int casts(void)
{
    int a = 3; T *p; int C = 4;
    T (b) = 5; T (c)[2]; T(*d) = &a;             /* declarations, not calls or casts */
    c[0] = 1; c[1] = 2; p = &b;
    { T T = 6, U = T + 1; a = (T) + 1; a += U; }  /* here (T) + 1 is an addition */
    a += (T) + 1;                                /* and here a cast of + 1 */
    a += (C) + 1;                                /* C is a variable: addition */
    a += (L) - 1;
    return a * 1000 + *p * 100 + c[0] * 10 + c[1] + *d - a;
}
static int inner(void)
{
    int r = sizeof(T);
    { char T[5]; r = r * 10 + sizeof(T); r = r * 10 + sizeof T; }
    { typedef char T; r = r * 10 + sizeof(T); { T T[7]; r = r * 10 + sizeof T; } }
    { int L = 8; r = r * 10 + L; { typedef short L; L v = 1; r = r * 10 + sizeof(L) + v; } r += L; }
    { enum { T = 9 }; r = r * 10 + T; }
    return r;
}
static int self(void) { int a = 7; { int b = a, a = sizeof a + b; return a * 10 + b; } }
static int statics(void) { static int n; { static int n = 10; n += 5; if (n > 25) return n; } return ++n; }
static int forsc(void) { int i, t = 0; for (i = 0; i < 3; i++) { int i2 = i * 2; static int acc; acc += i2; t = acc; } return t; }
static int extern_inner(void) { int x = 50; { extern int x; x++; return x; } }
static unsigned ft(const T, T *, C[3], unsigned T);
static unsigned ft(const T a, T *b, C *c, unsigned T) { return a + *b + c[1] + T; }
struct fwd; static int usefwd(struct fwd *p); struct fwd { int v; }; static int usefwd(struct fwd *p) { return p->v; }
struct lst { struct lst *next; struct other *o; } l1; struct other { struct lst l; int k; } o1 = { { 0, &o1 }, 33 };
int main(void)
{
    TT t; T a = 1; C b[3]; struct fwd fw; union f { int f; } uf;
    t.T = 5; b[1] = 3; fw.v = 21; uf.f = 22;
    I(t.T); I(x); I(sx.x); I(y1); I(f(4)); I(g(1, 2)); I(proto(3, &sx)); I(shadow(3)); I(labels(8)); I(tags()); I(casts()); I(inner()); I(self());
    I(statics()); I(statics()); I(statics()); I(statics()); I(forsc()); I(forsc()); I(extern_inner()); I(x); I(ft(1, &a, b, 4));
    I(usefwd(&fw)); I(f(uf.f)); l1.next = &o1.l; I(l1.next->o->k); I(o1.l.o->l.next == 0);
    { int printf_ = 1, main = 2, f = 3; I(printf_ + main + f); }
    return 0;
}
