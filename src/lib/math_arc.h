/* math_arc.h - what atan, atan2, asin and acos share */
#ifndef MATH_ARC_H
#define MATH_ARC_H

#include "math_impl.h"

#define PI_2_HI 1.5707963267948966
#define PI_2_LO 6.123233995736766e-17

/* atan c for every c of 2^-5 to 2^5 that has 5 fraction bits, plus half a unit
 * of the last one */
struct __math_arc {
    double hi, lo;
};
extern const struct __math_arc __math_arcs[320];

/* t + t^3 p(t^2) = atan t; p for |t| < 2^-7, and for |t| <= 2^-5 */
#define ARC_SHORT(u) (((u) * (1.0 / 5.0) - 1.0 / 3.0) - (u) * (u) * (1.0 / 7.0))
#define ARC_LONG(u) (((u) * (1.0 / 5.0) - 1.0 / 3.0) \
                 + (u) * (u) * (((u) * (1.0 / 9.0) - 1.0 / 7.0) \
                                + (u) * (u) * ((u) * (1.0 / 13.0) \
                                               - 1.0 / 11.0)))

/* q + t = a / (d + w), where q has 26 bits and so its product with d is
 * exact, and w is much smaller than d. sum is d + w, rounded; the quotient
 * rounded to a double remains in a. */
#define ARC_DIVIDE(a, d, w, sum) \
    (inv = 1.0 / (sum), \
     u = (a), \
     a = u * inv, \
     t = a * SPLIT, \
     q = t - (t - a), \
     t = ((u - q * (d)) - q * w) * inv, \
     u = a * a)

/* An upper limit for the relative error of atan and atan2 before the final
 * rounding */
#define ARC_ERROR (1.0 / 1152921504606846976.0) /* 2^-60 */

#endif
