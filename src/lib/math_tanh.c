/* math_tanh.c */
#include <math.h>
#include "math_hyper.h"

/* The slow way. With E = e^(2|x|) - 1, tanh |x| = E / (E + 2). */
static double slow(double x)
{
    long double e, r;
    double a;

    if (x == 0.0 || x != x)
        return x;
    a = x < 0.0 ? -x : x;
    if (a > 25.0) {                     /* 1 - tanh |x| is below 2^-71 */
        r = 1.0L;
    } else {
        e = __math_expm1l(2.0 * a);
        r = e / (e + 2.0L);
    }
    return (double)(x < 0.0 ? -r : r);
}

/* sinh a / cosh a. The quotient is q + l, where q is so short that its product
 * with the upper part of the cosine is exact, and l is what remains, divided.
 */
double tanh(double x)
{
    double a, h, l, g, f, inv, q;
    unsigned long sign;
    HYPER_VARIABLES;

    b.d = x;
    sign = b.u & SIGN_BIT;
    b.u ^= sign;
    a = b.d;
    if (!(a > 1e-30 && a < 25.0))
        return slow(x);
    HYPER_PREPARE(a);
    HYPER_SINE(h, l);
    HYPER_COSINE(g, f);
    inv = 1.0 / (g + f);
    q = (h + l) * inv;
    t = q * SPLIT;
    q = t - (t - q);
    t = g * SPLIT;
    t = t - (t - g);                            /* the upper half of g */
    l = ((h - q * t) + (l - q * (g - t + f))) * inv;
    t = q * HYPER_ERROR;
    b.d = q + (l + t);
    if (b.d != q + (l - t))
        return slow(x);
    b.u |= sign;
    return b.d;
}
