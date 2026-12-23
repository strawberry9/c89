#include "varargs.h"
int failures;
int isum(int n, ...) { va_list ap; int s = 0; va_start(ap, n); for (; n; n--) s += va_arg(ap, int); va_end(ap); return s; }
double dsum(int n, ...) { va_list ap; double s = 0; va_start(ap, n); for (; n; n--) s += va_arg(ap, double); va_end(ap); return s; }
long double ldsum(int n, ...) { va_list ap; long double s = 0; va_start(ap, n); for (; n; n--) s += va_arg(ap, long double); va_end(ap); return s; }
int fmt(char *out, const char *f, ...) { int r; va_list ap; va_start(ap, f); r = vsprintf(out, f, ap); va_end(ap); return r; }
int consume(const char *kinds, va_list ap)
{
    int n = 0;
    for (; *kinds; kinds++) {
        long double v = -1;
        switch (*kinds) { case 'i': v = va_arg(ap, int); break; case 'l': v = va_arg(ap, long); break; case 'd': v = va_arg(ap, double); break; case 'D': v = va_arg(ap, long double); break; }
        n++; CHECK(v == n);
    }
    return n;
}
long first_then(va_list *ap) { return va_arg(*ap, long); }
int relay(const char *kinds, ...) { va_list ap; int r; va_start(ap, kinds); r = consume(kinds, ap); va_end(ap); return r; }
float after_floats(float a, float b, float c, float d, float e, float g, float h, float i, float j, ...) { va_list ap; float r = a + b + c + d + e + g + h + i + j; va_start(ap, j); r += va_arg(ap, int); r += va_arg(ap, double); va_end(ap); return r; }
int call_through(vfn f) { return f(0, 7, 2.0) + (*f)(1, 9, 4.0); }
int structs(int n, ...)
{
    va_list ap; int i, t = 0; struct p p; struct q q; struct r r;
    va_start(ap, n);
    p = va_arg(ap, struct p); q = va_arg(ap, struct q); r = va_arg(ap, struct r); t = p.x + p.y + (int)q.a + q.b + r.a + r.b + r.c - n + 1;
    for (i = 0; i < 1; i++) { p = va_arg(ap, struct p); t += p.x + p.y; q = va_arg(ap, struct q); t += (int)q.a + q.b; t += va_arg(ap, struct r).a + 13; }
    t += (int)va_arg(ap, double); va_end(ap); return t;
}
