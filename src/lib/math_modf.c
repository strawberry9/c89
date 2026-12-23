/* math_modf.c */
#include <math.h>
#include "math_impl.h"

double modf(double x, double *iptr)
{
    Bits b, zero;
    int e;

    b.d = x;
    zero.u = b.u & SIGN_BIT;            /* a zero with the sign of x */
    e = EXPONENT(b.u) - 1023;
    if (e < 0) {
        *iptr = zero.d;
        return x;
    }
    if (e >= 52) {                      /* integral, infinite or NaN */
        *iptr = x;
        return x == x ? zero.d : x;
    }
    b.u &= ~(FRACTION_MASK >> e);
    *iptr = b.d;
    return x == b.d ? zero.d : x - b.d;
}
