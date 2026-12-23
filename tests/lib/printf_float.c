/* printf: %f %e %g with all flags; correct rounding; extreme magnitudes.
   Not glibc's output everywhere: for %#g and 999999.5, which rounds up to 1e+06, glibc 2.39
   prints 1.e+06, but with # trailing zeros are not removed (4.9.6.1): 1.00000e+06.
   printf_float.glibc has what glibc prints. */
#include <stdio.h>
#include <float.h>
#include <string.h>
#define N(a) ((int)(sizeof a / sizeof *a))
static const char *const flags[] = { "", "-", "+", " ", "0", "#", "-+", "+0", " 0", "#0", "-#", "+#0", "-0" };
static const char *const sizes[] = { "", "12", ".0", ".", ".1", ".3", "14.2", "3.10", "20.0", ".17" };
int main(void)
{
    static const double v[] = { 0.0, -0.0, 1.0, -1.5, 0.5, 2.5, 123456.789, -99999.95, 0.0001, 0.00001234, 1e15, 999999.5, 1e-7 };
    static const double hard[] = { 0.1, 0.125, 0.375, 1.005, 2.675, 1e21, 1e22, 1e23, 5e-324, 2.2250738585072014e-308, 1.7976931348623157e308, 9007199254740993.0, 0.3, 4.35, 1.0 / 3, 2.0 / 3, 9.5, 10.5, 9.995, 99.5, 0.95, 0.05, 0.25, 0.75, 1e100, 123456789012345678.0, 4503599627370496.5, 6.02214076e23, 1.6e-19 };
    char f[32], c; const char *cv; int i, j, k; double d;
    for (cv = "feEgG"; (c = *cv) != 0; cv++) for (i = 0; i < N(flags); i++) for (j = 0; j < N(sizes); j++) {
        sprintf(f, "[%%%s%s%c]", flags[i], sizes[j], c); printf("%s", f); for (k = 0; k < N(v); k++) printf(f, v[k]); putchar('\n');
    }
    for (k = 0; k < N(hard); k++) {
        d = hard[k]; printf("%f %e %g %G\n", d, d, d, d); printf("%.0f %.1f %.2f %.0e %.1e %.15g %.16g %.17g %.0g %.1g %.2g\n", d, d, d, d, d, d, d, d, d, d, d);
        printf("%.40f\n%.40e\n%.40g\n", d, d, d); printf("%.120e\n", d); printf("%.200g\n", d);
    }
    printf("%.400f\n", 5e-324); printf("%.450e\n", DBL_MIN); printf("%f\n", -DBL_MAX); printf("%.150f\n", DBL_MAX); printf("%.300g\n", 1e-5); printf("%#.300g\n", 100000.0);
    for (i = -20, d = 1e-20; i <= 20; i++, d *= 10) printf("%g %.3g %.10g %#g %e\n", d, d * 9.9996, d, d, d);
    for (i = 0; i <= 20; i++) printf("%.*f %.*e %.*g|", i, 0.5, i, 0.5, i, 0.5); putchar('\n'); for (i = 0; i <= 20; i++) printf("%.*f %.*e %.*g|", i, 999.99951171875, i, 999.99951171875, i, 999.99951171875); putchar('\n');
    for (d = 0.5; d < 12; d += 1) printf("%.0f ", d); for (d = 0.125; d < 2; d += 0.25) printf("%.2f ", d); for (d = 1.5e15; d < 1.6e15; d += 1.25e13) printf("%.2e ", d); putchar('\n');
    for (i = 1, d = 1; i <= 60; i++, d /= 2) printf("%.*f ", i % 25, d); putchar('\n'); for (i = 0, d = 1; i < 1000; i += 37, d *= 137438953472.0) printf("%.0f\n", d);
    { float fl = 0.1f; printf("%f %.10f %g %.9g\n", fl, fl, fl, fl); } printf("%g %g %g\n", FLT_MAX, FLT_MIN, FLT_EPSILON); printf("%.20g %.20g\n", DBL_EPSILON, DBL_MIN);
    printf("%+.3e % .3e %+f % g %+g\n", 12345.678, 12345.678, -0.0, -0.0, 0.0); printf("%5.1f|%-8.2e|%08.3f|%+08.3f|% 08.3f|%-8g|%8G|\n", 9.96, 1234.5, -3.14159, 3.14159, 3.14159, 1e-10, 1e10);
    printf("%d\n", sprintf(f, "%.3f", 1e10)); 
    return 0;
}
