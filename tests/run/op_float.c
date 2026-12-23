/* Floating arithmetic in all three types, signed zero, NaN, infinity. */
#include <stdio.h>
#include <float.h>
#define I(e) printf("%s = %d\n", #e, (int)(e))
#define D(e) printf("%s = %.17g\n", #e, (double)(e))
#define CMP(a, b) printf("%d%d%d%d%d%d%d ", a < b, a <= b, a > b, a >= b, a == b, a != b, !(a < b))
#define BR(c) ((c) ? 'T' : 'F')
#define TYPE(T, S) static void test_##S(T a, T b) { \
    T zero = 0, nan, inf, nz = -zero; int n = 0; \
    printf(#T ": "); printf("%.9g %.9g %.9g %.9g %.9g %.9g\n", (double)(a + b), (double)(a - b), (double)(a * b), (double)(a / b), (double)-a, (double)+b); \
    CMP(a, b); CMP(b, a); CMP(a, a); putchar('\n'); \
    inf = 1 / zero; nan = inf - inf; \
    CMP(nan, nan); CMP(nan, a); CMP(a, nan); CMP(inf, a); CMP(a, inf); CMP(nz, zero); putchar('\n'); \
    printf("%c%c%c%c%c ", BR(nan), BR(!nan), BR(zero), BR(nz), BR(!nz)); \
    printf("%c%c%c%c ", BR(nan && 1), BR(nan || 0), BR(a && b), BR(zero || nz)); \
    if (nan) n |= 1; if (!nan) n |= 2; if (nan == nan) n |= 4; if (nan != nan) n |= 8; \
    if (!(nan < a)) n |= 16; if (!(nan >= a)) n |= 32; if (nan < a || nan >= a) n |= 64; if (nz) n |= 128; \
    while (nan > a) { n |= 256; break; } do n += 512; while (nan < a); for (; nan <= a; ) { n |= 2048; break; } \
    printf("%d %d %d\n", n, 1 / nz < 0, 1 / -nz > 0); \
    b = a; b++; ++b; b--; printf("%g ", (double)b); printf("%g ", (double)(b++ + a)); b = -b; printf("%g\n", (double)b); }
TYPE(float, f)
TYPE(double, d)
TYPE(long double, l)
static double neg(double x) { return -x; }
static double poly(double x) { return ((3 * x - 2) * x + 1) * x - (x + 1) / (x - 1) * (x * x - (x + (x - (x * 2)))); }
static float faccum(int n) { float s = 0; int i; for (i = 1; i <= n; i++) s += 1.0f / i; return s; }
int main(void)
{
    double third = 1.0 / 3, big = DBL_MAX; float fbig = FLT_MAX; long double lt = 1.0L / 3;
    test_f(1.5f, 2.25f); test_d(1.5, 2.25); test_l(1.5L, 2.25L); test_d(-1e300, 1e-300); test_f(-7.5f, -0.1f);
    D(1 / neg(0.0)); D(neg(0.0)); D(0.0 - 0.0); D(-(0.0)); D(neg(0.0) + 0.0);
    I(third * 3 == 1); I((float)third == third); I(lt == third); I((double)lt == third); I(big * 2 > big); I(fbig * 2.0 > fbig); I(fbig * 2.0f == 2.0 * fbig);
    D(poly(2.5)); D(faccum(1000)); D(third + 1.0f); D(third * 3.0L); D(0.1f + 0.2f); D(0.1 + 0.2); D(0.1f + 0.2); D(1e16 + 1 - 1e16); D(1e16L + 1 - 1e16L);
    D(FLT_EPSILON); D(DBL_EPSILON); D(LDBL_EPSILON); I(1 + DBL_EPSILON > 1); I(1 + DBL_EPSILON / 2 > 1);
    D(DBL_MIN / 2); D(5 / 2 + 5 / 2.0); D(7 % 4 * 0.5); D('a' * 1.5); D(3u - 4 * 1.0); D(3u - 4 + 0.0);
    return 0;
}
