#include "kr.h"
int failures = 0;
int narrow(a, b, c, d) char a; short b; unsigned char c; unsigned short d; { return a + b * 10 + c * 100 + d * 1000; }
float flt(a, b) float a, b; { return a + b; }
double sum(a, b, c, d, e, f, g, h, i, j) double a, c, e, g, i; float b, d, f, h, j; { return a + b + c + d + e + f + g + h + i + j; }
struct s swap(x, a, b) struct s x; char a; float b; { x.a = a; x.b = b; return x; }
struct b bigs(n, x, m) struct b x; long m; { int i; for (i = 0; i < 9; i++) x.v[i] += n + m; return x; }
char *pick(i, a, b) char *a, *b; { return i ? b : a; }
long double ld(i, l, f) long double l; float f; { return i + l + f; }
int callback(f) int (*f)(); { return f('a', 2.5, 7); }
void nothing() { }
int with_proto(i, d, p) double d; char *p; { return i + (int)d + *p; }
int implicit_decl(s, f) short s; float f; { return s + (int)f; }
