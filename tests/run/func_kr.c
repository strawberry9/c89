/* Old-style definitions, implicit int, implicit declarations, default argument promotions. */
#include <stdio.h>
extern double sqrt(); extern void *malloc(); extern void free();
int add(a, b) int a, b; { return a + b; }
sub(a, b) { return a - b; }
double mix(c, s, f, d, l, p) char c; short s; float f; double d; long l; char *p; { return c + s * 2 + f * 4 + d * 8 + l * 16 + *p; }
static fsize(f, c, u) float f; unsigned char c; unsigned u; { return sizeof f * 100 + sizeof c * 10 + sizeof u; }
struct s { int a; double b; }; struct s mks(a, b) double b; { struct s r; r.a = a; r.b = b; return r; }
int sums(v, n, w) int v[], n; struct s w; { int i, s = 0; for (i = 0; i < n; i++) s += v[i]; return s + w.a + (int)w.b; }
int call(f, x) int (*f)(); { return (*f)(x, 1) + f(x, 2); } int callf(f, x) int f(); { return f(x, 3); }
noargs() { return 5; } void nothing() { } int trunc_c(c) char c; { return c; } int trunc_s(s) unsigned short s; { return s; } int reg(a, b) register int a; register char *b; { while (*b++) a++; return a; }
int unused_decl(a, b, c) long b; { return a + c + (int)b; } char retc(n) { return n; } float retf(x) double x; { return x; } unsigned char retuc(n) { return n; }
long many(a, b, c, d, e, f, g, h, i) long a, b, c, d, e, f; char g; float h; double i; { return a + b * 2 + c * 3 + d * 4 + e * 5 + f * 6 + g * 7 + (long)(h * 8) + (long)(i * 9); }
int noreturnvalue(x) int *x; { *x = 9; return; }
int main()
{
    int v[3]; char c = 1; short s = 2; float f = 3; char *p; struct s w; int x;
    v[0] = 1; v[1] = 2; v[2] = 3;
    printf("%d %d\n", add(3, 4), sub(3, 4)); printf("%g\n", mix(c, s, f, 4.0, 5L, "\006")); printf("%g\n", mix('\1', 2, 3.0, 4.0, (long)5, "\006")); printf("%d\n", fsize(1.0, 2, 3u));
    w = mks(3, 4.5); printf("%d %g\n", w.a, w.b); printf("%d\n", sums(v, 3, w)); printf("%d %d\n", call(add, 10), callf(sub, 10)); printf("%d\n", noargs()); nothing(); printf("%d %d\n", trunc_c(300), trunc_s(-1)); printf("%d\n", reg(3, "four"));
    printf("%d\n", unused_decl(1, 2L, 3)); printf("%d %g %d\n", retc(200), retf(0.1), retuc(511)); printf("%ld\n", many(1L, 2L, 3L, 4L, 5L, 6L, 7, 8.5, 9.5)); noreturnvalue(&x); printf("%d\n", x);
    printf("%g\n", sqrt(2.25)); p = malloc((unsigned long)4); p[0] = 'k'; p[1] = 0; puts(p); free(p);
    printf("%d\n", implicit(4, 'a')); printf("%d %d\n", implicit2(f, c, s), abs(-3)); { extern later(); printf("%d\n", later(6)); }
    return 0;
}
int implicit(a, b) { return a * 1000 + b; }
int implicit2(f, c, s) float f; char c; short s; { return (int)f * 100 + c * 10 + s; }
later(n) { return n * 7; }
