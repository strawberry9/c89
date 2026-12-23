/* Callee-saved registers, stack alignment at every call depth and argument count. */
#include "regs.h"
static long mul(long a, long b) { long r = a * b; char buf[32]; sprintf(buf, "%.1f", (double)r); return r + (buf[0] == 0); }
static long live(long p, long q, double x)
{
    long a = p + 1, b = p + 2, c = p + 3, d = q + 4, e = q + 5, f = q + 6, g = p * q, h = p ^ q; double u = x + 1, v = x * 2; int i;
    for (i = 0; i < 4; i++) { a += clobber(b, c, u); b += leaf(i); u += dclobber(v, 1.0f); c ^= d + clobber(e, f, v); d += mk4(g).d; h += apply(mul, i, e); g -= h; }
    return a + b * 3 + c * 5 + d * 7 + e * 11 + f * 13 + g * 17 + h * 19 + (long)(u * 4) + (long)v;
}
static long live_ref(long p, long q, double x)
{
    volatile long a = p + 1, b = p + 2, c = p + 3, d = q + 4, e = q + 5, f = q + 6, g = p * q, h = p ^ q; volatile double u = x + 1, v = x * 2; volatile int i;
    for (i = 0; i < 4; i++) { a += b - c + (long)u; b += i * 2 + 1; u += v / 2 + 1; c ^= d + e - f + (long)v; d += g + 3; h += i * e; g -= h; }
    return a + b * 3 + c * 5 + d * 7 + e * 11 + f * 13 + g * 17 + h * 19 + (long)(u * 4) + (long)v;
}
int main(void) { int i; for (i = 0; i < 5; i++) CHECK(live(i, 10 - i, i * 0.5) == live_ref(i, 10 - i, i * 0.5)); CHECK(depth(9, mul) == 9 * 8 / 2 * 2 + 0 * 1L + 18); CHECK(lots(2.0, 5) == 62 + 5); return failures; }
