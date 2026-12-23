/* Floating constants and their exact values. */
#include <stdio.h>
#include <string.h>
#include <float.h>
static void bits(const char *name, double d)
{
    unsigned long u;
    memcpy(&u, &d, sizeof u);
    printf("%s %016lx\n", name, u);
}
static void fbits(const char *name, float f)
{
    unsigned u;
    memcpy(&u, &f, sizeof u);
    printf("%s %08x\n", name, u);
}
static void lbits(const char *name, long double l)
{
    unsigned char b[16];
    int i;
    memcpy(b, &l, sizeof l);
    printf("%s ", name);
    for (i = 9; i >= 0; i--) printf("%02x", b[i]);
    putchar('\n');
}
#define B(x) bits(#x, x)
#define F(x) fbits(#x, x)
#define L(x) lbits(#x, x)
static double sd = 0.1;
static float sf = 0.1f;
static long double sl = 0.1L;
static float sfd = 0.1;
static long double sld = 0.1;
int main(void)
{
    B(0.0); B(1.0); B(-1.0); B(1.); B(.5); B(1e0); B(1E+2); B(1e-2); B(0.1);
    B(3.14159265358979323846); B(1e308); B(1.7976931348623157e308);
    B(2.2250738585072014e-308); B(4.9406564584124654e-324); B(1e22); B(1e23);
    B(9007199254740993.0); B(123456789012345678901234567890.0);
    B(00012.5); B(08.5); B(1e00005);
    B(0.1f); B(16777217.0f);
    F(0.1f); F(1e10f); F(3.4028234e38f); F(1.5F); F(1.17549435e-38f);
    F(16777217.0f); F(0.1);
    L(0.1L); L(1.0L); L(1e4000L); L(3.14159265358979323846264338L); L(0.1); L(0.1f);
    L(18446744073709551615.0L); L(1e-4000L);
    bits("sd", sd); fbits("sf", sf); lbits("sl", sl); fbits("sfd", sfd); lbits("sld", sld);
    printf("%d %d %d\n", FLT_DIG, DBL_DIG, LDBL_DIG);
    printf("%d\n", 0.1f == 0.1);
    printf("%d\n", 0.1L == 0.1);
    printf("%d\n", 0.5f == 0.5L);
    return 0;
}
