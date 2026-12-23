/* Division by constants, which compilers turn into multiplications and
 * shifts, against division by the same values unknown at compile time. */
#include <stdio.h>
#include <limits.h>

static int bad;
static unsigned long seed = 88172645UL;

static unsigned long next(void)
{
    seed = (seed * 1103515245UL + 12345UL) & 0xffffffffUL;
    return seed;
}

static unsigned long wide(void)
{
    unsigned long a;

    a = next();
    return ((a << 16) << 16) ^ next() ^ (a >> 7);
}

#define CHECK(type, x, d) { \
    static volatile type vd = (d); \
    type y = vd; \
    if ((x) / (d) != (x) / y || (x) % (d) != (x) % y \
        || ((x) % (d) == 0) != ((x) % y == 0)) { \
        bad++; \
        printf("%s / %s: wrong for %lu\n", #type, #d, (unsigned long)(x)); \
    } }

#define COMMON(type, x) \
    CHECK(type, x, 1) CHECK(type, x, 2) CHECK(type, x, 3) \
    CHECK(type, x, 5) CHECK(type, x, 6) CHECK(type, x, 7) \
    CHECK(type, x, 8) CHECK(type, x, 9) CHECK(type, x, 10) \
    CHECK(type, x, 11) CHECK(type, x, 12) CHECK(type, x, 13) \
    CHECK(type, x, 14) CHECK(type, x, 25) CHECK(type, x, 60) \
    CHECK(type, x, 100) CHECK(type, x, 125) CHECK(type, x, 641) \
    CHECK(type, x, 1000) CHECK(type, x, 1024) CHECK(type, x, 10007) \
    CHECK(type, x, 32767)

#define SIGNED(type, x) \
    CHECK(type, x, -1) CHECK(type, x, -2) CHECK(type, x, -3) \
    CHECK(type, x, -5) CHECK(type, x, -7) CHECK(type, x, -8) \
    CHECK(type, x, -10) CHECK(type, x, -1000) CHECK(type, x, -32767)

static void test_int(int x) { COMMON(int, x) CHECK(int, x, INT_MAX) }
static void test_minus(int x) { SIGNED(int, x) CHECK(int, x, INT_MIN) }
static void test_long(long x) { COMMON(long, x) CHECK(long, x, LONG_MAX) }
static void test_lminus(long x) { SIGNED(long, x) CHECK(long, x, LONG_MIN) }

static void test_unsigned(unsigned x)
{
    COMMON(unsigned, x)
    CHECK(unsigned, x, UINT_MAX)
    CHECK(unsigned, x, UINT_MAX - 1)
    CHECK(unsigned, x, UINT_MAX / 2 + 1)
    CHECK(unsigned, x, UINT_MAX / 2 + 2)
}

static void test_ulong(unsigned long x)
{
    COMMON(unsigned long, x)
    CHECK(unsigned long, x, ULONG_MAX)
    CHECK(unsigned long, x, ULONG_MAX - 1)
    CHECK(unsigned long, x, ULONG_MAX / 2 + 1)
    CHECK(unsigned long, x, ULONG_MAX / 2 + 2)
}

static void test(unsigned long x)
{
    int i = (int)(x & INT_MAX);
    long l = (long)(x & LONG_MAX);

    test_int(i);
    test_int(-i);
    test_minus(i);
    test_minus(-i);
    test_long(l);
    test_long(-l);
    test_lminus(l);
    test_lminus(-l);
    test_unsigned((unsigned)(x & UINT_MAX));
    test_ulong(x);
}

int main(void)
{
    unsigned long k;
    int i;

    for (k = 0; k < 70; k++) {
        test(k);
        test(ULONG_MAX - k);
        test((unsigned long)INT_MAX + k);
        test((unsigned long)LONG_MAX + k);
        test((unsigned long)UINT_MAX - k);
        test(k * 1000);
        test(k * 1000 - 1);
    }
    for (i = 0; i < 2000; i++)
        test(wide() >> i % 32);
    test_int(INT_MIN);
    test_long(LONG_MIN);
    printf("%d wrong\n", bad);
    return 0;
}
