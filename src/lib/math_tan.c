/* math_tan.c
 *
 * sin x / cos x, each computed as in math_sin.c. The quotient is q + l, where
 * q is so short that its product with the upper part of the cosine is exact,
 * and l is what remains, divided. */
#include <math.h>
#include "math_trig.h"

double tan(double x)
{
    const struct __math_sine *s, *c;
    double n, t, r, rh, rl, r2, sr, c1, sf, cf, sh, sl, ch, cl, inv, q, l;
    int k;
    Bits b;

    if (REDUCIBLE(x)) {
        REDUCE(x);
        if (r2 > TOO_CLOSE) {
            s = &__math_sines[k & 127];
            c = s + 64;
            sf = s->hi + s->lo;
            cf = c->hi + c->lo;
            c1 = COS_1;
            sr = SIN_R;
            t = c->hi * rh;             /* exact */
            sh = s->hi + t;
            sl = (s->hi - sh + t)
                + ((s->lo + (c->hi * rl + c->lo * r)) + (sf * c1 + cf * sr));
            t = s->hi * rh;             /* exact */
            ch = c->hi - t;
            cl = (c->hi - ch - t)
                + ((c->lo - (s->hi * rl + s->lo * r)) + (cf * c1 - sf * sr));

            inv = 1.0 / (ch + cl);
            q = (sh + sl) * inv;
            t = q * SPLIT;
            q = t - (t - q);
            t = ch * SPLIT;
            t = t - (t - ch);           /* the upper half of ch */
            l = ((sh - q * t) + (sl - q * (ch - t + cl))) * inv;
            t = q * TRIG_ERROR;
            r = q + (l + t);
            if (r == q + (l - t))
                return r;
        }
    }
    return __math_slow_tan(x);
}
