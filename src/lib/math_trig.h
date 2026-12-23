/* math_trig.h - what sin, cos and tan share */
#ifndef MATH_TRIG_H
#define MATH_TRIG_H

#include "math_impl.h"

/* pi / 128 in three parts; the first two have 29 bits, so that their products
 * with a number of up to 24 bits are exact */
#define STEP_1 0.024543692590668797
#define STEP_2 1.5501462201535088e-11
#define STEP_3 -1.9026643403084322e-20
#define STEPS_PER_UNIT 40.74366543152521           /* 128 / pi */

/* 2^24 steps, or nearly so */
#define REDUCIBLE(x) ((x) < 411000.0 && (x) > -411000.0)

/* sin(j pi / 128); hi has 26 bits */
struct __math_sine {
    double hi, lo;
};
extern const struct __math_sine __math_sines[320];

/* x = k pi / 128 + r, where r = rh + rl and rh has 26 bits. Every difference
 * here is exact, or what it lacks is added to rl. */
#define REDUCE(x) \
    b.d = (x) * STEPS_PER_UNIT + SHIFTER; \
    k = (int)(b.u & 0xFFFFFFFF); \
    n = b.d - SHIFTER; \
    t = (x) - n * STEP_1; \
    r = t - n * STEP_2; \
    rl = t - r - n * STEP_2; \
    t = r; \
    r = t - n * STEP_3; \
    rl += t - r - n * STEP_3; \
    t = r * SPLIT; \
    rh = t - (t - r); \
    rl += r - rh; \
    r2 = r * r

/* If r is closer to 0 than this, its relative error may be too large, as the
 * sum of the three steps has an error of 2^-92 or so. */
#define TOO_CLOSE (1.0 / 1152921504606846976.0)         /* r^2: 2^-60 */

/* cos r - 1 and sin r - r */
#define COS_1 (r2 * (r2 * (1.0 / 24.0 - r2 * (1.0 / 720.0)) - 0.5))
#define SIN_R (r * r2 * (r2 * (1.0 / 120.0 - r2 * (1.0 / 5040.0)) - 1.0 / 6.0))

/* An upper limit for the relative error before the final rounding */
#define TRIG_ERROR (1.0 / 1152921504606846976.0)        /* 2^-60 */

#endif
