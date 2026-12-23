/* #if arithmetic, defined, nesting and skipped groups. */
#include <stdio.h>
#include <limits.h>
#define T(n, e) printf("%d %s\n", n, (e) ? "yes" : "NO")
#define A 5
#define B
#define ZERO 0
#define FN(x) ((x) * 2)
#define DEFD defined_is_not_here
int main(void)
{
    int n = 0;
#if A == 5 && FN(A) == 10
    puts("1 ok");
#else
    puts("1 bad");
#endif
#if defined A && defined(B) && !defined C && !defined ( D )
    puts("2 ok");
#endif
#if undefined_name || int || while || sizeof
    puts("3 bad: identifiers and keywords must be 0");
#else
    puts("3 ok");
#endif
#if -1 > 0u
    puts("4 ok");
#endif
#if -1 > 0
    puts("5 bad");
#else
    puts("5 ok");
#endif
#if (0 ? 0u : -1) > 0
    puts("6 ok");
#endif
#if -1 / 2 == 0 && -7 % 3 == -1 && 7 / -2 == -3
    puts("7 ok");
#endif
#if 0xffffffff == 4294967295 && 0xffffffff > 0 && 0xffffffff + 1 != 0
    puts("8 ok");
#endif
#if LONG_MAX + 0u > LONG_MAX - 1 && ULONG_MAX == -1 && ULONG_MAX + 1 == 0
    puts("9 ok");
#endif
#if 1 ? 2 : (1 / 0)
    puts("10 ok");
#endif
#if 0 && (1 / 0) || 1 || (1 / 0)
    puts("11 ok");
#endif
#if 'a' == 97 && '\n' == 10 && '\377' < 0 && 'ab' != 0
    puts("12 ok");
#endif
#if (1 << 4 | 3) == 19 && (0xf0 >> 4 ^ 1) == 14 && ~0 == -1 && !0 && +3 == 3 && - -3 == 3
    puts("13 ok");
#endif
#if 1 + 2 * 3 - 4 / 2 == 5 && 10 - 3 - 2 == 5 && 1 < 2 == 1 && (2 & 3 == 3) == 0
    puts("14 ok");
#endif
#if 1 ? 0 ? 1 : 2 : 3
    puts("15 ok");
#endif
#if -1 >> 1 == -1 && 1L << 40 != 0 && 1ul << 63 >> 63 == 1
    puts("16 ok");
#endif

#if 0
    puts("bad");
#elif ZERO
    puts("bad");
#elif 1
    puts("17 ok");
#elif 1
    puts("bad");
#else
    puts("bad");
#endif

#if 0
# if 1
    puts("bad");
# else
    puts("bad");
# endif
# error not reached
# include "does-not-exist"
# nonsense directive in a skipped group
# define A 6
# if garbage ( / "x" +
# elif more garbage )
# endif
#else
# ifdef A
#  ifndef C
    puts("18 ok");
#  endif
# endif
#endif

#if 1
#elif this is not evaluated (
    puts("bad");
#endif

#define EXPR A > 4 && A < 6
#if EXPR
    puts("19 ok");
#endif
#ifdef B
    n++;
#undef B
#undef B
#endif
#ifndef B
    n++;
#endif
#undef NEVER_DEFINED
    printf("20 %d\n", n);
    T(21, A == 5);
# /* null directive with comment */
#
    /**/ # /**/ if /**/ 1 /**/
    puts("22 ok");
    /**/ # /**/ endif /**/
    return 0;
}
