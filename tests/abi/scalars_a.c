/* Scalar arguments and results of every type; narrow types; stack arguments. */
#include "scalars.h"
static volatile int neg = -2, big = 0x12345;
int main(void)
{
    signed char c = -100; unsigned char uc = 200; short s = -30000; unsigned short us = 60000; int i = 5; float f = 1.5f;
    double d = 0; const char *str = 0; long double ld = 0; enum color old = RED;
    CHECK(ret_sc(neg) == -2); CHECK(ret_uc(neg) == 254); CHECK(ret_s(neg) == -2); CHECK(ret_us(neg) == 65534); CHECK(ret_sc(big) == 0x45); CHECK(ret_s(big) == 0x2345); CHECK(ret_us(big * 8) == 0x1a28);
    CHECK(ret_i(neg) == -2); CHECK(ret_u(4000000000u) == 4000000000u); CHECK(ret_l(-5000000000L) == -5000000000L); CHECK(ret_ul(~0ul) == ~0ul); CHECK(ret_f(0.1) == 0.1f); CHECK(ret_d(0.1) == 0.1); CHECK(ret_ld(0.1L) == 0.1L); CHECK(ret_p(&i) == &i);
    CHECK(ret_uc(neg) + ret_sc(neg) == 252); CHECK((ret_us(neg) >> 4) == 4095); CHECK(ret_s(neg) < 0); CHECK(ret_u(1) - 2 > 0);
    CHECK(narrow(c, uc, s, us, -7, 4000000000u, 1L << 40, 'x', s, uc) == -100 + 200 * 2L - 30000 * 3L + 60000 * 4L - 7 * 5 + 4000000000L * 6 + (1L << 40) + 'x' * 8 - 30000 * 9L + 200 * 10);
    CHECK(narrow(c + 1, uc + 1, s - 1, us + 1, uc, us, c, us, uc, c) == -99 + 201 * 2L - 30001 * 3L + 60001 * 4L + 200 * 5 + 60000 * 6L - 100 + 96 * 8 + 200 * 9 + 156 * 10);
    CHECK(floats(1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13) == 1 - 2 + 3 - 4 + 5 - 6 + 7 - 8 + 9 - 10 + 11 - 12 + 13);
    CHECK(mixed('a', 1.5f, 3, 2.5, 4, 5.5L, &i, f, 6, 7.5, -8, -9, 10, 1, 2, 3, 4, 5) == 97 + 1.5 + 3 + 2.5 + 4 + 5.5 + 5 + 1.5 + 6 + 7.5 - 8 - 9 + 10 + 15);
    CHECK(many(1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15) == 1240);
    out(&i, &d, &str, &ld); CHECK(i == 42); CHECK(d == 4.25); CHECK(str[1] == 'k'); CHECK(ld == 1.0L / 3);
    CHECK(rotate(BLUE, &old) == RED); CHECK(old == BLUE); CHECK(rotate(RED, &old) == GREEN);
    return failures;
}
