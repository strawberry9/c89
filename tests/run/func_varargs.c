/* User-defined variadic functions with every promoted argument type and structures. */
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
struct i2 { int a, b; }; struct d2 { double a, b; }; struct mix { long l; double d; }; struct f3 { float a, b, c; }; struct big { long a[4]; }; struct ch { char c[3]; }; struct ld { long double l; }; typedef int (*fnp)(int); typedef int *ip;
static int sum(int n, ...) { va_list ap; int s = 0; va_start(ap, n); while (n--) s += va_arg(ap, int); va_end(ap); return s; }
static double dsum(int n, ...) { va_list ap; double s = 0; va_start(ap, n); while (n--) s += va_arg(ap, double); va_end(ap); return s; }
static int twice(int x) { return 2 * x; }
static void any(const char *f, ...)
{
    va_list ap; va_start(ap, f);
    for (; *f; f++) switch (*f) {
    case 'i': printf("%d ", va_arg(ap, int)); break; case 'u': printf("%u ", va_arg(ap, unsigned)); break; case 'l': printf("%ld ", va_arg(ap, long)); break; case 'L': printf("%lu ", va_arg(ap, unsigned long)); break;
    case 'd': printf("%g ", va_arg(ap, double)); break; case 'D': printf("%Lg ", va_arg(ap, long double)); break; case 's': printf("%s ", va_arg(ap, char *)); break; case 'p': printf("%d ", *va_arg(ap, ip)); break; case 'f': printf("%d ", va_arg(ap, fnp)(21)); break;
    case '2': { struct i2 s; s = va_arg(ap, struct i2); printf("{%d %d} ", s.a, s.b); } break; case 'e': { struct d2 s; s = va_arg(ap, struct d2); printf("{%g %g} ", s.a, s.b); } break; case 'm': { struct mix s; s = va_arg(ap, struct mix); printf("{%ld %g} ", s.l, s.d); } break;
    case '3': { struct f3 s; s = va_arg(ap, struct f3); printf("{%g %g %g} ", s.a, s.b, s.c); } break; case 'b': { struct big s; s = va_arg(ap, struct big); printf("{%ld %ld} ", s.a[0], s.a[3]); } break; case 'c': { struct ch s; s = va_arg(ap, struct ch); printf("{%.3s} ", s.c); } break;
    case 'x': printf("%ld ", va_arg(ap, struct mix).l); break; case 'X': { struct ld s; s = va_arg(ap, struct ld); printf("{%Lg} ", s.l); } break; }
    va_end(ap); putchar('\n');
}
static int vhelp(char *out, const char *fmt, va_list ap) { return vsprintf(out, fmt, ap); }
static int fmt(char *out, const char *fmt, ...) { int r; va_list ap; va_start(ap, fmt); r = vhelp(out, fmt, ap); va_end(ap); return r; }
static int step(va_list *ap) { return va_arg(*ap, int); } static int viaptr(int n, ...) { va_list ap; int r = 0; va_start(ap, n); while (n--) r = r * 10 + step(&ap); r = r * 10 + va_arg(ap, int); va_end(ap); return r; }
static int again(int n, ...) { va_list ap; int a, b; va_start(ap, n); a = va_arg(ap, int); va_end(ap); va_start(ap, n); b = va_arg(ap, int); b += va_arg(ap, int); va_end(ap); return a * 100 + b; }
static double fixed(int a, double b, long c, struct i2 s, float *f, char d, ...) { va_list ap; double r; va_start(ap, d); r = va_arg(ap, int); r += va_arg(ap, double) + va_arg(ap, int); va_end(ap); return r + a + b + c + s.a + s.b + *f + d; }
static long named9(long a, long b, long c, long d, long e, long f, long g, long h, long i, ...) { va_list ap; long r; va_start(ap, i); r = va_arg(ap, long); r = r * 10 + va_arg(ap, long); va_end(ap); return r + a + b + c + d + e + f + g + h + i; }
int main(void)
{
    char c = -1; unsigned char uc = 200; short s = -300; float f = 1.5f; int x = 7; struct i2 a = { 1, 2 }; struct d2 e = { 1.5, 2.5 }; struct mix m = { 3, 4.5 }; struct f3 g = { 1, 2, 3 }; struct big b = { { 1, 2, 3, 4 } }; struct ld l = { 9.5L }; struct ch h = { "abc" }; char buf[200];
    printf("%d %d %d\n", sum(0), sum(3, 1, 2, 3), sum(12, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12)); printf("%g %g\n", dsum(2, 1.5, 2.5), dsum(11, 1., 2., 3., 4., 5., 6., 7., 8., 9., 10., 11.));
    any("iiidu", c, uc, s, f, 4000000000u); any("lLdDspf", -1L, ~0ul, 2.5, 3.5L, "str", &x, twice); any("dididididididididi", 1., 1, 2., 2, 3., 3, 4., 4, 5., 5, 6., 6, 7., 7, 8., 8, 9., 9);
    any("2em3bX", a, e, m, g, b, l); any("iiiii2i2im", 1, 2, 3, 4, 5, a, 6, a, 7, m); any("iiiimimlx", 1, 2, 3, 4, m, 5, m, 6L, m); any("ddddddde3dd", 1., 2., 3., 4., 5., 6., 7., e, g, 8., 9.); any("iDiDXiD", 1, 2.L, 3, 4.L, l, 5, 6.L); any("iiiiiiiDiX", 1, 2, 3, 4, 5, 6, 7, 8.L, 9, l); any("bibcic", b, 1, b, h, 2, h);
    x = fmt(buf, "%d-%s-%c-%5.2f-%lx-%Lg-%d-%d-%g", 1, "two", '3', 4.0, 5L, 6.0L, 7, 8, 9.0); printf("%d %s\n", x, buf); printf("%d %d\n", viaptr(3, 1, 2, 3, 4), viaptr(8, 1, 2, 3, 4, 5, 6, 7, 8, 9)); printf("%d\n", again(0, 4, 5)); printf("%g\n", fixed(1, 2.5, 3L, a, &f, 'a', 10, 0.25, 20)); printf("%ld\n", named9(1L, 2L, 3L, 4L, 5L, 6L, 7L, 8L, 9L, 5L, 6L));
    return 0;
}
