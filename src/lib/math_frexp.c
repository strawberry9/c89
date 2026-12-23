/* math_frexp.c */
#include <math.h>
#include "math_impl.h"

double frexp(double x, int *exp)
{
    Bits b;
    int e;

    *exp = 0;
    b.d = x;
    e = EXPONENT(b.u);
    if (x == 0.0 || e == 0x7FF)
        return x;
    if (e == 0) {                       /* subnormal */
        b.d = x * 18014398509481984.0;  /* 2^54 */
        e = EXPONENT(b.u) - 54;
    }
    *exp = e - 1022;
    b.u = (b.u & (SIGN_BIT | FRACTION_MASK)) | (unsigned long)1022 << 52;
    return b.d;
}
