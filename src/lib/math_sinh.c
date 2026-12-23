/* math_sinh.c */
#include <math.h>
#include "math_hyper.h"

/* The slow way. With E = e^|x| - 1, sinh |x| = (E + E / (E + 1)) / 2, where
 * nothing cancels. */
static double slow(double x)
{
    long double e, r;
    double a;

    if (x == 0.0 || x - x != 0.0)       /* zero, infinite or NaN */
        return x;
    a = x < 0.0 ? -x : x;
    if (a > 800.0)                      /* far out of range */
        a = 800.0;
    e = __math_expm1l(a);
    r = (e + e / (e + 1.0L)) / 2.0L;
    return __math_narrow(x < 0.0 ? -r : r);
}

double sinh(double x)
{
    double a, h, l;
    unsigned long sign;
    HYPER_VARIABLES;

    b.d = x;
    sign = b.u & SIGN_BIT;
    b.u ^= sign;
    a = b.d;
    if (!(a > 1e-30 && a < 700.0))
        return slow(x);
    HYPER_PREPARE(a);
    HYPER_SINE(h, l);
    t = h * HYPER_ERROR;
    b.d = h + (l + t);
    if (b.d != h + (l - t))
        return slow(x);
    b.u |= sign;
    return b.d;
}
