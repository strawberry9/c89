/* math_hyper.h - what sinh, cosh and tanh share
 *
 * With a = k ln 2 / 128 + r, P = 2^(k / 128) / 2 and M = 2^(-k / 128) / 2,
 *     sinh a = (P - M) cosh r + (P + M) sinh r
 *     cosh a = (P + M) cosh r + (P - M) sinh r
 * without cancellation. Each is computed as a sum of two doubles, where only
 * the large terms need care. */
#ifndef MATH_HYPER_H
#define MATH_HYPER_H

#include "math_impl.h"

/* The variables that the macros below use */
#define HYPER_VARIABLES \
    double n, t, r, rh, rl, r2, p, m, p_lo, m_lo, c1, sr; \
    double c, c_lo, ch, cl, s, s_lo, sh, sl; \
    int k; \
    Bits b

/* Prepare for 0 <= a < 700: a = k ln 2 / 128 + rh + rl, where rh has 26 bits;
 * c + c_lo = P + M, and ch + cl is the same with 26 bits in ch; s likewise is
 * P - M; c1 = cosh r - 1, and sr = sinh r - r. */
#define HYPER_PREPARE(a) \
    b.d = (a) * STEPS_PER_E + SHIFTER; \
    k = (int)(b.u & 0xFFFFFFFF); \
    n = b.d - SHIFTER; \
    t = (a) - n * STEP_HI;                      /* exact */ \
    r = t - n * STEP_LO; \
    rl = t - r - n * STEP_LO; \
    t = r * SPLIT; \
    rh = t - (t - r); \
    rl += r - rh; \
    r2 = r * r; \
    c1 = r2 * (0.5 + r2 * (1.0 / 24.0 + r2 * (1.0 / 720.0))); \
    sr = r * r2 * (1.0 / 6.0 + r2 * (1.0 / 120.0)); \
    b.u = (unsigned long)(1022 + (k >> 7)) << 52; \
    p = b.d * __math_powers[k & 127][0]; \
    p_lo = b.d * __math_powers[k & 127][1]; \
    k = -k; \
    b.u = (unsigned long)(1022 + (k >> 7)) << 52; \
    m = b.d * __math_powers[k & 127][0]; \
    m_lo = b.d * __math_powers[k & 127][1]; \
    c = p + m; \
    c_lo = (p - c + m) + (p_lo + m_lo); \
    t = c * SPLIT; \
    ch = t - (t - c); \
    cl = c - ch + c_lo; \
    s = p - m; \
    s_lo = (p - s - m) + (p_lo - m_lo); \
    t = s * SPLIT; \
    sh = t - (t - s); \
    sl = s - sh + s_lo

/* h + l = sinh a, or cosh a */
#define HYPER_SINE(h, l) \
    t = ch * rh;                                /* exact */ \
    h = s + t; \
    l = (s - h + t) + ((s_lo + (ch * rl + cl * r)) + (s * c1 + c * sr))
#define HYPER_COSINE(h, l) \
    t = sh * rh;                                /* exact */ \
    h = c + t; \
    l = (c - h + t) + ((c_lo + (sh * rl + sl * r)) + (c * c1 + s * sr))

/* An upper limit for the relative error before the final rounding */
#define HYPER_ERROR (1.0 / 1152921504606846976.0)       /* 2^-60 */

#endif
