/* Pointer arithmetic, comparison, subtraction, conversion. */
#include <stdio.h>
#include <stddef.h>
#define I(e) printf("%s = %ld\n", #e, (long)(e))
struct s { int a; char c[5]; double d; } sa[5];
struct inc; static struct inc *ip1, *ip2;
static int f1(int x) { return x + 1; }
static int f2(int x) { return x + 2; }
int main(void)
{
    int a[10], *p = a, *q = &a[7], i, m[3][4], (*mp)[4] = m, *z = 0; const int *cp = p; void *vp = q;
    char *c = (char *)a; struct s *s = sa; long l = -2; unsigned u = 2; unsigned char uc = 3; int (*fp)(int) = f1, (*fq)(int) = &f1;
    double *dp = &sa[2].d; int *pa[3], **pp = pa;
    for (i = 0; i < 10; i++) a[i] = i * i;
    for (i = 0; i < 12; i++) m[i / 4][i % 4] = i;
    I(q - p); I(p - q); I(q - cp); I((char *)q - c); I(&s[3] - s); I((char *)&s[3] - (char *)s); I(&sa[4].d - dp == 2 * (long)sizeof(struct s) / 8);
    I(*(p + 3)); I(*(3 + p)); I(p[4]); I(5[p]); I(q[l]); I(*(q - u)); I(q[-1]); I(*(q + l)); I(p[uc]); I((p + u)[uc]);
    I(p < q); I(p <= q); I(p > q); I(p >= p); I(p == a); I(p != q); I(p == 0); I(0 != p); I(z == 0); I(!z); I(!p); I(p && z); I(p || z); I(p ? 1 : 0);
    I(p == cp); I(vp == q); I(q == vp); I(vp > (void *)p); I(ip1 == ip2); I(z == (void *)0);
    I(&a[10] - a); I(&a[10] > &a[9]); I(z == NULL);
    I(m[2][1]); I(*(*(m + 1) + 2)); I((*mp)[3]); I(mp[1][0]); I(*mp[2]); I((mp + 1)[1][1]); I(&m[2] - mp); I(&m[1][0] - &m[0][0]); I(**m); I(*m[1]);
    I(sizeof m[0]); I(sizeof *mp); I(sizeof mp); I(sizeof &m); I(sizeof *&m); I((char *)(&m + 1) - (char *)m);
    I(fp == fq); I(fp == f2); I(fp != 0); I((fp = f2)(1)); I((*fp)(1)); I((**fp)(1)); I((i ? f1 : f2)(5)); I((&f1)(6));
    pp[0] = p; pp[1] = q; *(pp + 2) = z; I(*pp[1]); I(**++pp); I(pp - pa); I(*++*pp); I(pa[1] - a); I(pp[1] == 0);
    p = a; I(*p++); I(*p); I(*++p); I((*p)++); I(*p); I(++*p); I(*p--); I(p - a); I(-*p); I(!*p);
    I((long)(int *)16L); I((int)(long)(char *)5 + 1); I((unsigned long)(void *)&a[1] - (unsigned long)a);
    I(offsetof(struct s, d)); I(offsetof(struct s, c));
    I(((struct s *)vp == (struct s *)(void *)q));
    s = &sa[1]; s->c[2] = 7; (*s).a = 8; (s + 1)->d = 2.5; I(sa[1].c[2]); I(*(sa[1].c + 2)); I(sa[1].a); I((++s)->d * 2); I(s-- - sa); I(s->a);
    I(*(int *)(void *)(char *)(sa + 1)); I(*&*&a[3]); I(&a[3] == a + 3); I((i ? p : 0) == p); I((i ? 0 : p) == 0); I((i ? vp : p) == q);
    { char *str = "abc", *e = str; while (*e) e++; I(e - str); I("abc"[2]); I(*(str + 1)); }
    { char (*as)[6] = &"hello"; I(sizeof *as); I((*as)[1]); }
    return 0;
}
