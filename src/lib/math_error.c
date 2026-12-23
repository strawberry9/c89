/* math_error.c - reporting domain and range errors */
#include <errno.h>
#include <math.h>
#include "math_impl.h"

/* The result for an argument x outside the domain. A NaN is not an error and
 * is passed on. */
double __math_invalid(double x)
{
    if (x != x)
        return x;
    errno = EDOM;
    return (x - x) / (x - x);
}

double __math_erange(double result)
{
    errno = ERANGE;
    return result;
}

/* Round a finite, nonzero exact result to double. */
double __math_narrow(long double x)
{
    double r;

    r = (double)x;
    if (r == 0.0 || r == HUGE_VAL || r == -HUGE_VAL)
        errno = ERANGE;
    return r;
}
