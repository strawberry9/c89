/* Variadic calls, va_list handed across the boundary, library calls with doubles. */
#include "varargs.h"
static int start(const char *kinds, ...) { va_list ap; int r; va_start(ap, kinds); r = consume(kinds, ap); va_end(ap); return r; }
static long two(int n, ...) { va_list ap; long a, b; va_start(ap, n); a = first_then(&ap); b = va_arg(ap, long); va_end(ap); return a * 100 + b; }
static int mine(int n, ...) { va_list ap; int r; va_start(ap, n); r = va_arg(ap, int) - (int)va_arg(ap, double); va_end(ap); return r; }
int main(void)
{
    char buf[200]; char c = -3; short s = 300; float f = 0.5f; unsigned char uc = 255; struct p p = { 1, 2 }; struct q q = { 3, 4 }; struct r r = { 5, 6, 7 };
    CHECK(isum(0) == 0); CHECK(isum(3, 1, 2, 3) == 6); CHECK(isum(5, c, s, uc, 'a', 1) == -3 + 300 + 255 + 97 + 1); CHECK(isum(10, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10) == 55);
    CHECK(dsum(1, f) == 0.5); CHECK(dsum(12, 1., 2., 3., 4., 5., 6., 7., 8., 9., 10., 11., 12.) == 78); CHECK(ldsum(3, 1.0L, 2.0L, 0.5L) == 3.5L);
    CHECK(fmt(buf, "%d %s %.2f %c %ld %Lg %g %u %d", 1, "two", 3.0, '4', 5L, 6.5L, f, 8u, 9) == 26); CHECK(strcmp(buf, "1 two 3.00 4 5 6.5 0.5 8 9") == 0);
    CHECK(start("idldiididdlidddddi", 1, 2., 3L, 4., 5, 6, 7., 8, 9., 10., 11L, 12, 13., 14., 15., 16., 17., 18) == 18); CHECK(relay("iDdDi", 1, 2.L, 3., 4.L, 5) == 5);
    CHECK(two(0, 7L, 8L) == 708); CHECK(after_floats(1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11.0) == 66); CHECK(call_through(mine) == 5 + 5); CHECK(structs(1, p, q, r, p, q, r, 1.5) == 1 + 2 + 3 + 4 + 5 + 6 + 7 + 3 + 7 + 18 + 1);
    sprintf(buf, "%d%d%d%d%d%d%g%g", 1, 2, 3, 4, 5, 6, 7.5, 8.5); CHECK(strcmp(buf, "1234567.58.5") == 0);
    return failures;
}
