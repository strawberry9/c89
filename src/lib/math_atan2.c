/* math_atan2.c
 *
 * The arctangent of a quotient v = small / big <= 1. For c near v,
 *     atan v = atan c + atan((small - c big) / (big + c small)),
 * which needs no exact v. The angle is that, or pi/2 or pi minus or plus it.
 * It is computed as h + l, where only the large terms need care. If the error
 * leaves no doubt about how to round that, it is the result; otherwise
 * math_atan2l.s has the last word. */
#include <math.h>
#include "math_arc.h"

double atan2(double y, double x)
{
    double big, small, sum, a, a2, c, d, w, inv, q, t, u, h, l, base, base_lo;
    unsigned long sign_y, sign_x;
    int i, minus;
    Bits b;

    b.d = y;
    sign_y = b.u & SIGN_BIT;
    b.u ^= sign_y;
    small = b.d;
    b.d = x;
    sign_x = b.u & SIGN_BIT;
    b.u ^= sign_x;
    big = b.d;
    minus = sign_x != 0;
    base = base_lo = 0.0;
    if (small > big) {
        t = small;
        small = big;
        big = t;
        minus = !minus;
        base = PI_2_HI;
        base_lo = PI_2_LO;
    } else if (minus) {
        base = 2.0 * PI_2_HI;
        base_lo = 2.0 * PI_2_LO;
    }
    /* far from overflow and underflow, and not zero, infinite or NaN */
    if (!(big < 1e250 && big > 1e-250 && small > big * 1e-12))
        return __math_slow_atan2(y, x);

    b.d = small / big;
    i = (int)(b.u >> 47) - (1018 << 5);         /* exponent, 5 more bits */
    t = big * SPLIT;
    d = t - (t - big);                          /* the upper half of big */
    if (i < 0) {
        w = big - d;
        a = small;
        ARC_DIVIDE(a, d, w, big);
        h = q;
        l = t + a * u * ARC_LONG(u);
    } else {
        b.u = (b.u & ~(((unsigned long)1 << 47) - 1)) | (unsigned long)1 << 46;
        c = b.d;                                /* 7 bits */
        a = small - c * d;                      /* exact */
        w = c * (big - d);                      /* exact */
        a2 = a;
        a -= w;
        a2 = a2 - a - w;                        /* what a lacks */
        t = small * SPLIT;
        u = t - (t - small);
        sum = big + c * small;
        t = sum * SPLIT;
        d = t - (t - sum);
        /* d + w = big + c small; in this order all but the last product and
         * sum are exact */
        w = big - (d - c * u) + c * (small - u);
        ARC_DIVIDE(a, d, w, sum);
        t += a2 * inv;
        h = __math_arcs[i].hi + q;
        l = (__math_arcs[i].hi - h + q)
            + (__math_arcs[i].lo + t + a * u * ARC_SHORT(u));
    }
    if (minus) {
        h = -h;
        l = -l;
    }
    t = h;
    h = base + t;                               /* base is larger, or 0 */
    l = (base - h + t) + (base_lo + l);
    t = h * ARC_ERROR;
    b.d = h + (l + t);
    if (b.d != h + (l - t))
        return __math_slow_atan2(y, x);
    b.u |= sign_y;
    return b.d;
}
