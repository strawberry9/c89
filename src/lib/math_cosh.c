/* math_cosh.c */
#include <math.h>
#include "math_hyper.h"

/* The slow way */
static double slow(double x)
{
    long double e;

    if (x < 0.0)
        x = -x;
    if (x - x != 0.0)                   /* infinite or NaN */
        return x;
    if (x > 800.0)                      /* far out of range */
        x = 800.0;
    e = __math_expl(x, 0.0L);
    return __math_narrow((e + 1.0L / e) / 2.0L);
}

double cosh(double x)
{
    double a, h, l;
    HYPER_VARIABLES;

    a = x < 0.0 ? -x : x;
    if (!(a < 700.0))
        return slow(x);
    HYPER_PREPARE(a);
    HYPER_COSINE(h, l);
    t = h * HYPER_ERROR;
    r = h + (l + t);
    return r == h + (l - t) ? r : slow(x);
}
