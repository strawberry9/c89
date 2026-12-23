/* math_impl.h - shared by the implementation of <math.h>
 *
 * Results are computed in x87 extended precision, whose 11 extra bits leave
 * an error of a few thousandths of an ulp on top of the final rounding to
 * double. Where 64 bits are not enough, a value is held as an unevaluated sum
 * of two parts. The code assumes the default modes: round to nearest, x87
 * precision control at 64 bits, exceptions masked. */
#ifndef MATH_IMPL_H
#define MATH_IMPL_H

/* The bits of a double: sign, 11 exponent bits (bias 1023), 52 fraction bits. */
typedef union Bits {
    double d;
    unsigned long u;
} Bits;

#define SIGN_BIT ((unsigned long)1 << 63)
#define FRACTION_MASK (((unsigned long)1 << 52) - 1)
#define EXPONENT(bits) ((int)((bits) >> 52 & 0x7FF))

#define SPLIT 134217728.0               /* 2^27: halves the bits of a double */
#define SHIFTER 6755399441055744.0      /* 1.5 2^52: adding it rounds */

/* ln 2 / 128; the first part has few enough bits for exact products */
#define STEP_HI (23816355774.0 / 4398046511104.0)
#define STEP_LO 1.2655086083325438e-13
#define STEPS_PER_E 184.6649652337873

/* 2^(j / 128), and what rounding took from it */
extern const double __math_powers[128][2];

/* math_log.c, math_exp.c */
extern int __math_quick_log(double x, double *hi, double *lo);
extern int __math_quick_exp(double x, double t, double error, double *result);

/* math_sqrt.s; the square root of x >= 0. The compiler replaces calls by an
 * instruction, so that nothing has to be saved around them. */
extern double __math_root(double x);

/* math_sincosl.s, math_tanl.s, math_asinl.s, math_atanl.s,
 * math_atan2l.s */
extern double __math_slow_sin(double x);
extern double __math_slow_cos(double x);
extern double __math_slow_tan(double x);
extern double __math_slow_asin(double x);
extern double __math_slow_acos(double x);
extern double __math_slow_atan(double x);
extern double __math_slow_atan2(double y, double x);

/* math_logl.s */
extern double __math_slow_log(double x);
extern double __math_slow_log10(double x);

/* math_error.c */
extern double __math_invalid(double x);         /* NaN, and EDOM unless x is */
extern double __math_erange(double result);     /* sets ERANGE */
extern double __math_narrow(long double x);     /* to double, checking range */

/* math_expl.s; the arguments of the first two must be below 2000 or so */
extern long double __math_expl(long double x, long double t);  /* e^(x + t) */
extern long double __math_expm1l(long double x);               /* e^x - 1 */
extern long double __math_exp2l(long double x);                /* 2^x */

/* math_scalel.s */
extern long double __math_scalel(long double x, int n);        /* x * 2^n */

#endif
