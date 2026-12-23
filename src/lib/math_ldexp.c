/* math_ldexp.c */
#include <math.h>
#include "math_impl.h"

double ldexp(double x, int exp)
{
    if (x == 0.0 || x - x != 0.0)       /* zero, infinite or NaN */
        return x;
    return __math_narrow(__math_scalel(x, exp));
}
