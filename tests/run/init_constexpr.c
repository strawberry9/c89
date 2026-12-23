/* Address constants and constant expressions in static initializers. */
#include <stdio.h>
#include <stddef.h>
#define I(e) printf("%s = %ld\n", #e, (long)(e))
struct in { char c; int v[4]; }; struct s { int a; struct in in[3]; double d; char *name; } s = { 1, { { 'a', { 1, 2, 3, 4 } } }, 2.5, "nm" };
static int arr[10] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 }, m[3][4] = { { 0 }, { 0, 1, 2, 3 }, { 9 } };
int *p0 = arr, *p1 = &arr[3], *p2 = arr + 4, *p3 = 5 + arr, *p4 = &arr[10] - 3, *p5 = &*arr, *p6 = &*(arr + 2), *p7 = &s.in[1].v[2], *p8 = s.in[0].v + 1, *p9 = &(&s)->a;
int *q0 = m[1], *q1 = &m[1][2], *q2 = *(m + 2), *q3 = *m + 3, (*q4)[4] = m + 1, (*q5)[4] = &m[2]; double *dp = &s.d; char *cp = &s.in[0].c, *cp2 = (char *)&s + sizeof(int);
char *str = "literal", *str2 = "literal" + 3, *str3 = &"literal"[4], strarr[] = "lit"; void *vp = &arr[1]; void *np = 0, *np2 = (void *)0; int *np3 = (int *)0, *np4 = NULL;
struct s *self = &s; struct link { struct link *next; int v; } l1, l2 = { &l1, 2 }, l1 = { &l2, 1 }, ring = { &ring, 3 };
static int fn(int x) { return x + 1; } int (*fp)(int) = fn, (*fp2)(int) = &fn, (*fp3)(int) = *fn, (*fps[])(int) = { fn, 0, &fn }; void (*vfp)(void) = (void (*)(void))fn;
unsigned long addr = (unsigned long)&arr[2]; long off = offsetof(struct s, in[1].v[1]); int *pc = (int *)(void *)&arr[6]; int *pt = 1 ? &arr[7] : 0;
int e1 = 3 + 4 * 5 - 6 / 4 % 3, e2 = (1 << 10 | 0xf) & ~3 ^ 1, e3 = 5 > 3 && 2 < 1 || !0, e4 = 1 ? 2 : 1 / 1, e5 = sizeof arr / sizeof *arr, e6 = -7 / 2, e7 = -7 % 3, e8 = -16 >> 2, e9 = 'a' + 1, e10 = (char)300, e11 = (int)2.9 + (int)-2.9, e12 = (unsigned char)-1, e13 = -1 < 0u, e14 = -1L < 0u;
unsigned u1 = -1, u2 = 0u - 1 >> 1, u3 = 4000000000u + 1000000000u, u4 = 3000000000u / 7, u5 = -5 / 2u; unsigned long ul1 = -1, ul2 = 1ul << 63, ul3 = ~0ul / 10, ul4 = 0xffffffffu + 1, ul5 = 0xffffffffu + 1ul; long li1 = 1L << 40, li2 = -1u, li3 = 2147483647 + 1L, li4 = (int)0x80000000u;
double d1 = 1 / 3, d2 = 1 / 3.0, d3 = 1e3 * 2 + .5, d4 = -0.0, d5 = 3, d6 = 1.0f / 3, d7 = (float)0.1, d8 = 1 ? 1 : 2.0, d9 = 18446744073709551615ul, d10 = 1.5 > 1, d11 = -(2.5 - 5); float f1 = 1.0 / 3, f2 = 16777217; long double ld1 = 1.0L / 3; int i1 = 2.9, i2 = 1e9, i3 = 1.5 + 1.5, i4 = !0.5, i5 = 0.5 && 1; char c1 = 65.7;
int sz[sizeof(struct s) > 10 ? 3 : 1], sz2[(int)4.5], sz3['c' - 'a'], sz4[!0 + 1], sz5[sizeof(char[3]) * 2 + (3 == 3)];
int main(void)
{
    static int *ls = &arr[8]; static struct s *sp = &s; static int loc = 5; static int *ploc = &loc; static char *lstr[] = { "x", "yy" }; int i;
    I(p0 - arr); I(p1 - arr); I(p2 - arr); I(p3 - arr); I(p4 - arr); I(p5 - arr); I(p6 - arr); I(p7 == &s.in[1].v[2]); I(*p8); I(*p9); I(*q0); I(*q1); I(*q2); I(*q3); I((*q4)[3]); I(**q5); I(*dp * 2); I(*cp); I(*cp2);
    printf("%s %s %s %s %s\n", str, str2, str3, strarr, s.name); I(vp == arr + 1); I(!np && !np2 && !np3 && !np4); I(self->a); I(l2.next->v); I(l1.next->v); I(ring.next->next->v);
    I(fp(1) + fp2(2) + fp3(3) + fps[2](4)); I(fps[1] == 0); I(((int (*)(int))vfp)(9)); I(*(int *)addr); I(off); I(*pc); I(*pt); I(*ls); I(sp->a); I(*ploc); I(sizeof lstr); I(lstr[1][1]);
    I(e1); I(e2); I(e3); I(e4); I(e5); I(e6); I(e7); I(e8); I(e9); I(e10); I(e11); I(e12); I(e13); I(e14); I(u1); I(u2); I(u3); I(u4); I(u5); I(ul1); I(ul2); I(ul3); I(ul4); I(ul5); I(li1); I(li2); I(li3); I(li4);
    printf("%.17g %.17g %g %g %g %.17g %.17g %g %g %g %g %.9g %g %.21Lg\n", d1, d2, d3, d4, d5, d6, d7, d8, d9, d10, d11, f1, f2, ld1); I(i1); I(i2); I(i3); I(i4); I(i5); I(c1);
    I(sizeof sz); I(sizeof sz2); I(sizeof sz3); I(sizeof sz4); I(sizeof sz5);
    for (i = 0; i < 2; i++) switch (i) { case (int)0.5: puts("c0"); break; case sizeof(char): puts("c1"); }
    return 0;
}
