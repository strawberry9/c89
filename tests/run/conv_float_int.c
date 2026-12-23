/* Conversions between floating and integral types. */
#include <stdio.h>
#define I(e) printf("%s = %ld\n", #e, (long)(e))
#define U(e) printf("%s = %lu\n", #e, (unsigned long)(e))
#define D(e) printf("%s = %.17g\n", #e, (double)(e))
#define L(e) printf("%s = %.21Lg\n", #e, (long double)(e))
static unsigned long ulmax = 18446744073709551615ul, ulmid = 9223372036854775808ul;
static unsigned long ulround = 9223372036854777856ul, ulodd = 9223372036854777857ul;
static double gd = 3; static float gf = 7; static int gi = 3.99; static unsigned char guc = 200.7;
static unsigned long gul = 1e19; static long double gld = 18446744073709551615ul;
int main(void)
{
    double d = 3.99, nd = -3.99, big = 1e19, big2 = 9223372036854775808.0, small = -0.5;
    float f = 2.5f, nf = -200.75f, fb = 1.5e19f;
    long double ld = 12345678901234567.0L, lbig = 18446744073709551615.0L, ln = -7.9L;
    char c = -5; unsigned char uc = 250; short s = -300; unsigned short us = 65000;
    int i = -16777217; unsigned u = 4294967295u; long l = -9007199254740993L;
    unsigned long small_ul = 1000;
    I(d); I(nd); I((int)d); I((char)nd); I((short)nf); I((int)f); I(small);
    I((unsigned char)uc * 1.0); I((unsigned)3000000000.0); I((unsigned short)(double)us);
    U(big); U(big2); U(fb); U(lbig); U(9223372036854774784.0); I(ld); I(ln); U((unsigned)(float)4e9f);
    D(c); D(uc); D(s); D(us); D(i); D(u); D(l); D(ulmax); D(ulmid); D(ulround); D(ulodd); D(small_ul);
    D((float)c); D((float)uc); D((float)i); D((float)u); D((float)l); D((float)ulmax);
    D((float)ulmid); D((float)small_ul); D((float)ulodd); D((float)16777219ul);
    L(ulmax); L(ulmid); L(l); L(i); L(u); L(ulodd); L((long double)(double)ulmax);
    L(d); L(f); D((double)ld); D((float)ld); D((float)0.1); D((float)0.1L); D(0.1f); L(0.1f);
    D(gd); D(gf); I(gi); I(guc); U(gul); L(gld);
    I(d > 3); I(u + 0.5 > u); I(!d); I(!0.0); I(f && 1); I(small ? 1 : 2);
    D(i + 0.25); D(u * 2.0); D(1 / 2 * 1.0); D(1 / 2.0);
    i = 10; i *= 1.55; I(i);
    i = 10; i += 0.9; I(i);
    i = 7; i /= 2.0f; I(i);
    uc = 100; uc *= 2.5; I(uc);
    c = 5; c -= 7.5; I(c);
    small_ul = 5; small_ul += 1e19; U(small_ul);
    l = 5; l *= -0.5L; I(l);
    d = 10; d /= 4; D(d); d -= 'a'; D(d); f = 1; f /= 3; D(f); f += ulmid; D(f);
    ld = 1; ld /= 3; L(ld); ld += 1; L(ld);
    i = f = 3.7; I(i); d = i = 3.7; D(d);
    return 0;
}
