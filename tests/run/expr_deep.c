/* Deep expressions, register pressure, calls nested in expressions. */
#include <stdio.h>
static int f(int a, int b) { return a * 3 - b; } static double g(double a, double b) { return a * 0.5 + b; } static long six(long a, long b, long c, long d, long e, long h) { return a + 2 * b + 3 * c + 4 * d + 5 * e + 6 * h; } static long nine(int a, long b, char c, short d, unsigned e, long h, int i, char j, long k) { return a - b + c - d + e - h + i - j + k; } static double dten(double a, double b, double c, double d, double e, double p, double q, double r, float s, double t) { return a - b + c - d + e - p + q - r + s - t; }
static float fmixed(int i, float a, long l, double b, char c, float d) { return i * a + l * b + c * d; } static int id(int x) { return x; } static double di(double x) { return x; }
int main(void)
{
    int a = 1, b = 2, c = 3, d = 4, i; int v[8] = { 3, 1, 4, 1, 5, 2, 6, 7 }; double x = 1.5, y = 2.5, z = -0.5; unsigned u = 7; long l = 1000000007L; long double q = 2.25L;
    printf("%d\n", ((((a + b) * (c + d)) - ((a - b) * (c - d))) * (((a * b) + (c * d)) - ((a + d) * (b + c)))) + ((((a + c) * (b + d)) ^ ((a | d) & (b | c))) << ((a + b) % (c + d))));
    printf("%d\n", (a + (b + (c + (d + (a * (b + (c * (d + (a - (b - (c - (d - (a ^ (b ^ (c ^ (d ^ (a + (b * (c + (d * (a + b))))))))))))))))))))));
    printf("%d\n", f(f(f(a, b), f(c, d)), f(f(b, a), f(d, c))) + f(a, f(b, f(c, f(d, a)))) * f(f(f(f(a, 1), 2), 3), 4));
    printf("%g\n", g(g(g(x, y), g(y, z)), g(g(z, x), g(y, y))) * (x + g(x, y) * (y + g(z, x) * (z + g(y, z) * (x + y)))));
    printf("%g\n", ((x + y) * (y + z) - (x * y) / (y * z)) / (((x - y) * (z - x) + (y / x)) * ((x + z) - (y * y)) + (((x * x) + (y * y)) - ((z * z) + (x * z)))));
    printf("%d\n", v[v[v[v[v[0]]]]] + v[v[1] + v[3]] * v[f(1, v[1])] - v[id(v[2]) % id(3)]);
    printf("%ld\n", six(six(1, 2, 3, 4, 5, 6), id(a) + b, six(a, b, c, d, a, b) * 2, v[2], -1, six(6, 5, 4, 3, 2, 1)));
    printf("%ld\n", nine(1, 2L, 3, 4, 5u, 6L, 7, 8, nine(9, 8L, 7, 6, 5u, 4L, 3, 2, 1L)));
    printf("%g\n", dten(1, 2, 3, 4, 5, 6, 7, 8, 9, dten(x, y, z, x, y, z, x, y, z, x)));
    printf("%g\n", fmixed(2, 1.5f, 3L, 2.5, 4, 0.5f) + (float)f(1, 2) * fmixed(a, x, b, y, c, z));
    printf("%lu\n", (l * u + (l ^ u)) % (u * 100ul + id(3)) / (l > u ? id(2) : id(3)));
    printf("%Lg\n", (q * x + l % 10) * (q + a) / (q - id(1)) - (x * q - (q + (q * (q + (q - 1))))));
    printf("%g\n", di(x) + (di(y) * (di(z) + di(x) * (id(3) + di(y)))) - id(4) / di(2));
    a = b = c = d = 5;
    a += b -= c *= d /= 2;
    printf("%d %d %d %d\n", a, b, c, d);
    i = 0;
    v[i] = v[i + 1] = v[i + 2] = 9;
    printf("%d %d %d %d\n", v[0], v[1], v[2], v[3]);
    printf("%d\n", 100 / (a = 5) % 7 * 3 - -4 - +2 + ~b);
    printf("%d\n", 1 + 2 << 3 - 1 & 0xff ^ 3 | 4 == 4 && 5 != 6);
    printf("%d\n", 10 - 5 - 2 + (24 / 4 / 2) + (2 * 3 % 4) + (1 << 2 << 1) + (64 >> 2 >> 1));
    printf("%d\n", (id(1) ? id(2) : id(3)) + (id(0) ? id(4) : id(5)) * (id(1) && id(0) || id(1)) + !id(0) * -id(7));
    b = 7; c = 3; d = 4;
    printf("%d\n", (u / (c + 11) << d) % 13 + (int)(l >> d) % (b + 7) + (a << b % 3 + 1));
    printf("%ld\n", l / (i = 3) * (a = 2) % (b + 100L) - (l - l / c * c) * d);
    return 0;
}
