#include "regs.h"
int failures;
long clobber(long a, long b, double x) { long r[12], s = 0, t = a, u = b, v = a ^ b, w = a + b, y = a * 3; int i; for (i = 0; i < 12; i++) r[i] = (a + i) * (b - i) + t++ - u-- + v + w * y; for (i = 0; i < 12; i++) s ^= r[i]; if (s == 0x7777777777L) { printf("never\n"); failures++; } return a - b + (long)x; }
double dclobber(double a, float b) { double x = a * 2, y = a / 4, z = x * y - a * a / 2; char t[40]; sprintf(t, "%g %g %g %d", x, y, z, 1); return a / 2 + b + z; }
int leaf(int i) { return i * 2 + 1; }
long apply(long (*f)(long, long), long a, long b) { long k = a + b, m = a - b; long r = f(a, b); return k + m == 2 * a ? r : -1; }
struct four mk4(long a) { struct four f; f.a = a; f.b = a + 1; f.c = a + 2; f.d = a + 3; return f; }
/* printf with a double needs an aligned stack; the frame size varies with n */
static int seven(int a, int b, int c, int d, int e, int f, int g) { char t[64]; return sprintf(t, "%.2f", a + b + c + d + e + f + g + 0.25) > 0; }
static int eight(int a, int b, int c, int d, int e, int f, int g, int h) { char t[64]; return sprintf(t, "%.2f %Lf", a + b + c + d + e + f + g + h + 0.25, 1.0L) > 0; }
long depth(int n, long (*f)(long, long)) { char pad[3]; pad[0] = n; if (n == 0) return 0; return depth(n - 1, f) + f(n - 1, 2) + seven(1, 2, 3, 4, 5, 6, n) + eight(1, 2, 3, 4, 5, 6, 7, pad[0]); }
double lots(double a, int n) { double b = a * 2, c = b * 2, d = c * 2, e = d * 2; int k = leaf(n); double r = a + b + c + d + e; return r + dclobber(0, 5.0f) + (k - 11); }
