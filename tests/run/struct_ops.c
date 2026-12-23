/* Structure and union assignment, nesting, self reference, volatile and const members. */
#include <stdio.h>
#include <string.h>
#define I(e) printf("%s = %d\n", #e, (int)(e))
struct c1 { char c; }; struct c3 { char c[3]; }; struct c7 { char c[7]; }; struct m { int a; double d; char c[5]; short s; }; struct big { int a[100]; struct m m; }; union u { int i; double d; char c[12]; struct { short lo, hi; } p; };
struct in { struct { int x, y; } pt[2]; union { int i; char c[4]; } u; struct in *self; };
static struct big gb1, gb2; static struct c3 g3 = { "ab" };
static int cnt; static struct m *pick(struct m *p) { cnt++; return p; }
int main(void)
{
    struct c1 a1 = { 'x' }, b1; struct c3 a3 = { "xyz" }, b3[3]; struct c7 a7 = { "sevensv" }, b7; struct m m1 = { 1, 2.5, "four", 5 }, m2, ma[3], *pm; union u u1, u2; struct in n1, n2, *pn = &n1; struct big b; int i; char guard[8] = "guard!!";
    b1 = a1; I(b1.c); memset(b3, '.', sizeof b3); b3[1] = a3; printf("%.9s\n", b3[0].c); b7 = a7; printf("%.7s %s\n", b7.c, guard); b3[2] = b3[0] = g3; I(b3[2].c[1]);
    m2 = m1; m1.a = 100; I(m2.a); I(m2.d * 2); puts(m2.c); I(m2.s); I((m1 = m2).a); ma[0] = ma[1] = ma[2] = m2; I(ma[0].s + ma[1].a); m1 = m1; I(m1.a); 
    pm = ma; pm->a = 50; *(pm + 1) = *pm; pm[2] = *pm; pm++; I(ma[1].a); *pick(&m1) = *pick(&ma[1]); I(m1.a); I(cnt); (*pick(&m1)).s++; pick(&m1)->s += 2; I(m1.s); I(cnt); I((pm->a, pm)->a); I((&*pm)->a);
    for (i = 0; i < 100; i++) gb1.a[i] = i; gb1.m = m2; gb2 = gb1; b = gb2; { int s = 0; for (i = 0; i < 100; i++) s += b.a[i]; I(s); } I(b.m.s); I(memcmp(&gb1, &gb2, sizeof gb1.a) == 0);
    u1.d = 1.0; u2 = u1; I(u2.d); u1.i = 0x00020001; I(u1.p.lo); I(u1.p.hi); I(u1.c[0]); u2 = u1; I(u2.i); I(&u1.i == (void *)&u1.d); I((void *)u1.c == (void *)&u1);
    pn->pt[1].y = 4; pn->u.i = 0x41424344; pn->self = &n2; n1.pt[0].x = 1; n1.pt[0].y = 2; n1.pt[1].x = 3; n2 = *pn; I(n2.pt[1].y); I(n2.u.c[0]); I(n1.self->self->self == &n2); n1.self->pt[1].x = 77; I(n2.pt[1].x); I(sizeof n1.pt); I(sizeof pn->u.c); I(sizeof(((struct in *)0)->pt[0]));
    { struct m *const cp = &m1; const struct m *pc = &m1; volatile struct m vm; vm.a = 3; vm.a++; cp->a = 8; I(pc->a + vm.a); m2 = *pc; I(m2.a); }
    { struct { int a; } x, y; x.a = 1; y = x; I(y.a); } { struct z { struct z *n; } z; z.n = &z; I(z.n->n->n == &z); }
    { const struct m cm = m1; struct m t; t = cm; I(t.a); I((i ? t : cm).a); } { int k = 1; struct m w[2]; w[k--] = m1; w[k] = w[k + 1]; I(w[0].a); I(k); }
    return 0;
}
