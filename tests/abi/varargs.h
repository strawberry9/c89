#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#define CHECK(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); failures++; } } while (0)
extern int failures;
int isum(int n, ...); double dsum(int n, ...); long double ldsum(int n, ...); int fmt(char *out, const char *f, ...);
int consume(const char *kinds, va_list ap); long first_then(va_list *ap); int relay(const char *kinds, ...); float after_floats(float a, float b, float c, float d, float e, float g, float h, float i, float j, ...);
typedef int (*vfn)(int, ...); int call_through(vfn f); int structs(int n, ...);
struct p { int x, y; }; struct q { double a; long b; }; struct r { long a, b, c; };
