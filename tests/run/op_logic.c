/* && || ! ?: , and short circuit evaluation, in value and control contexts. */
#include <stdio.h>
#define I(e) printf("%s = %d\n", #e, (int)(e))
static char trace[64]; static int nt;
static int t(int c, int v) { trace[nt++] = c; trace[nt] = 0; return v; }
#define TR(e) do { int r_; nt = 0; trace[0] = 0; r_ = (e); printf("%s = %d [%s]\n", #e, r_, trace); } while (0)
struct s { int a, b; } s1 = { 1, 2 }, s2 = { 3, 4 };
int main(void)
{
    int a = 3, z = 0; double d = 0.25, dz = 0; char *p = "x", *np = 0; long big = 0x100000000L; unsigned char uc = 0;
    TR(t('a', 1) && t('b', 0)); TR(t('a', 0) && t('b', 1)); TR(t('a', 1) || t('b', 1)); TR(t('a', 0) || t('b', 5));
    TR(t('a', 0) && t('b', 1) || t('c', 2)); TR(t('a', 1) || t('b', 1) && t('c', 0)); TR((t('a', 1) || t('b', 1)) && t('c', 0));
    TR(!(t('a', 1) && t('b', 0)) && !t('c', 0)); TR(t('a', 1) ? t('b', 7) : t('c', 8)); TR(t('a', 0) ? t('b', 7) : t('c', 8));
    TR((t('a', 5), t('b', 6))); TR(t('a', 0) ? 1 : t('b', 0) ? 2 : 3); TR(t('a', 2) && t('b', 3) && t('c', 4));
    I(big && 1); I(!big); I(big ? 1 : 2); I(d && 1); I(!d); I(dz || 0); I(p && !np); I(!p); I(!!a); I(!a == 0); I(-!a); I(!uc); I(uc || big);
    if (big) puts("big true"); if (d) puts("d true"); if (!dz) puts("dz false"); if (np) puts("bad"); else puts("np false");
    I(a > 2 && a < 4); I(z ? a : -a); I((a > 2) + (a > 3) + (a != 0)); I(a == 3 == 1); I(1 < a < 2); I(a & 1 == 1); I(a | z && z);
    I((z ? s1 : s2).a); I((a ? s1 : s2).b); I(*(z ? "ab" : "cd")); I((a ? p : 0) == p); I((a ? (void *)0 : p) == 0);
    I((a ? 1 : 2.5) / 2 * 4); I((a, z, 9)); I((a ? z : a) ? 1 : 2);
    a = z ? 1 : 0, z = 5; I(a); I(z);
    (a ? (void)(z = 1) : (void)(z = 2)); I(z);
    for (a = 0, z = 10; a < z; a++, z--) ; I(a); I(z);
    a = 5; a && (a = 9); I(a); a || (a = 10); I(a);
    { int x = 0; x = x++ < 1 && x == 1; I(x); }
    { int i, bits = 0; for (i = 0; i < 16; i++) if ((i & 1 && i & 2) || (!(i & 4) && i & 8)) bits |= 1 << i; I(bits); }
    { int cnt = 0, i; for (i = 0; i < 10; i++) cnt += i > 3 && i < 7 ? 2 : i == 9; I(cnt); }
    I(sizeof(a ? 1 : 1L)); I(sizeof(a && 1L)); I((char)257 && 1);
    return 0;
}
