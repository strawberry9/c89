/* Every operand type pair for assignment, arithmetic, comparison and compound assignment. */
#include <stdio.h>
#define TYPES(X, a) X(a, char, c) X(a, signed char, sc) X(a, unsigned char, uc) X(a, short, s) X(a, unsigned short, us) X(a, int, i) X(a, unsigned, u) X(a, long, l) X(a, unsigned long, ul) X(a, float, f) X(a, double, d) X(a, long double, ld)
#define TYPES2(X, a) X(a, char, c) X(a, signed char, sc) X(a, unsigned char, uc) X(a, short, s) X(a, unsigned short, us) X(a, int, i) X(a, unsigned, u) X(a, long, l) X(a, unsigned long, ul) X(a, float, f) X(a, double, d) X(a, long double, ld)
static char vc = 100; static signed char vsc = -3; static unsigned char vuc = 200; static short vs = -300; static unsigned short vus = 40000; static int vi = -30000; static unsigned vu = 3000000000u; static long vl = -2000000000L; static unsigned long vul = 10000000000000000000ul; static float vf = 2.5f; static double vd = 1234.75; static long double vld = 99.125L;
/* arithmetic in the common type, comparison, conditional, sizeof */
#define PAIR(T1, T2, b) { T2 y = v##b; printf(" %.12Lg %.12Lg %.12Lg %.12Lg %d%d%d %d %.12Lg\n", (long double)(x + y), (long double)(x - y), (long double)(x * y), (long double)(x / y), x < y, x >= y, x == y, (int)sizeof(x + y), (long double)(y ? x : y)); }
#define INNER(a, T2, b) PAIR(a, T2, b)
/* x op= y where the result is known to fit */
#define COMP(a, T2, b) { T2 y = 3; x = 20; x += y; t += x; x -= y; t = t * 3 + x; x *= y; t = t * 3 + x; x /= y; t = t * 3 + x; x = y; t += x; y = x; t += y; x += y++; t += x; x = -y + 10; t += x; }
#define OUTER(name, T1, a) static void arith_##a(void) { T1 x = v##a; puts(#T1); TYPES(INNER, T1) } static void comp_##a(void) { T1 x; long double t = 0; TYPES(COMP, 0) printf(#T1 " %.18Lg\n", t); }
TYPES2(OUTER, 0)
#define CALL(x, T, a) arith_##a(); comp_##a();
int main(void)
{
    TYPES(CALL, 0)
    return 0;
}
