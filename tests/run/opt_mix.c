/* What an optimizer can get wrong: more variables in use than there are
 * registers, across calls and in loops; moves that form cycles; memory that
 * changes behind a pointer; volatile objects; loops that must not run code
 * moved out of them; dense switches with constant operands. */
#include <stdio.h>

static int calls;

static int count(int x)
{
    calls++;
    return x + calls;
}

static double half(double x)
{
    calls++;
    return x / 2.0;
}

static long many_ints(int n)
{
    int i;
    long a0 = 60, a1 = 79, a2 = 48, a3 = 35, a4 = 18, a5 = 24,
        a6 = 87, a7 = 1, a8 = 44, a9 = 65, a10 = 60, a11 = 78,
        a12 = 11, a13 = 43, a14 = 71, a15 = 79, a16 = 90, a17 = 6,
        a18 = 94, a19 = 49, a20 = 22, a21 = 91, a22 = 58, a23 = 93;

    for (i = 0; i < n; i++) {
        a0 += (a13 ^ a5) % 177;
        a1 += (a7 ^ a1) % 118;
        a2 += (a4 ^ a16) % 897;
        a3 += (a18 ^ a2) % 797;
        a4 += (a22 ^ a12) % 813;
        a5 += (a23 ^ a3) % 946;
        a6 += (a9 ^ a6) % 695;
        a7 += (a7 ^ a23) % 817;
        a8 += (a13 ^ a2) % 796;
        a9 += (a8 ^ a6) % 411;
        a10 += (a8 ^ a10) % 833;
        a11 += (a1 ^ a6) % 730;
        a12 += (a0 ^ a13) % 61;
        a13 += (a12 ^ a15) % 147;
        a14 += (a0 ^ a7) % 439;
        a15 += (a23 ^ a3) % 992;
        a16 += (a19 ^ a0) % 129;
        a17 += (a18 ^ a6) % 921;
        a18 += (a6 ^ a10) % 13;
        a19 += (a2 ^ a4) % 557;
        a20 += (a0 ^ a16) % 91;
        a21 += (a18 ^ a15) % 555;
        a22 += (a6 ^ a13) % 75;
        a23 += (a12 ^ a6) % 659;
        a3 += count((int)(a17 % 1000));
    }
    return a0 * 1 + a1 * 2 + a2 * 3 + a3 * 4 + a4 * 5 + a5 * 6 +
        a6 * 7 + a7 * 8 + a8 * 9 + a9 * 10 + a10 * 11 + a11 * 12 +
        a12 * 13 + a13 * 14 + a14 * 15 + a15 * 16 + a16 * 17 + a17 * 18 +
        a18 * 19 + a19 * 20 + a20 * 21 + a21 * 22 + a22 * 23 + a23 * 24;
}

static double many_doubles(int n)
{
    int i;
    double d0 = 98.0, d1 = 12.0, d2 = 90.0, d3 = 75.0, d4 = 19.0, d5 = 23.0,
        d6 = 78.0, d7 = 93.0, d8 = 6.0, d9 = 7.0, d10 = 35.0, d11 = 72.0,
        d12 = 88.0, d13 = 78.0, d14 = 20.0, d15 = 96.0, d16 = 35.0, d17 = 95.0,
        d18 = 74.0, d19 = 5.0, d20 = 16.0, d21 = 91.0, d22 = 52.0, d23 = 31.0;

    for (i = 0; i < n; i++) {
        d0 = (d5 + d19) / 2.0;
        d1 = (d16 + d1) / 2.0;
        d2 = (d23 + d11) / 2.0;
        d3 = (d21 + d16) / 2.0;
        d4 = (d18 + d18) / 2.0;
        d5 = (d22 + d2) / 2.0;
        d6 = (d11 + d3) / 2.0;
        d7 = (d18 + d11) / 2.0;
        d8 = (d14 + d6) / 2.0;
        d9 = (d12 + d6) / 2.0;
        d10 = (d18 + d23) / 2.0;
        d11 = (d0 + d12) / 2.0;
        d12 = (d19 + d10) / 2.0;
        d13 = (d0 + d13) / 2.0;
        d14 = (d3 + d6) / 2.0;
        d15 = (d7 + d14) / 2.0;
        d16 = (d8 + d10) / 2.0;
        d17 = (d2 + d9) / 2.0;
        d18 = (d20 + d9) / 2.0;
        d19 = (d3 + d16) / 2.0;
        d20 = (d1 + d0) / 2.0;
        d21 = (d12 + d17) / 2.0;
        d22 = (d13 + d15) / 2.0;
        d23 = (d11 + d22) / 2.0;
        d5 += half(d11);
        d7 = i;
    }
    return d0 * 1.0 + d1 * 2.0 + d2 * 3.0 + d3 * 4.0 + d4 * 5.0 + d5 * 6.0 +
        d6 * 7.0 + d7 * 8.0 + d8 * 9.0 + d9 * 10.0 + d10 * 11.0 + d11 * 12.0 +
        d12 * 13.0 + d13 * 14.0 + d14 * 15.0 + d15 * 16.0 + d16 * 17.0 + d17 * 18.0 +
        d18 * 19.0 + d19 * 20.0 + d20 * 21.0 + d21 * 22.0 + d22 * 23.0 + d23 * 24.0;
}

static int rotate(int a, int b, int c, int d, int n)
{
    int t;

    while (n-- > 0) {                   /* a cycle of four */
        t = a;
        a = b;
        b = c;
        c = d;
        d = t;
        if (n % 3 == 0) {               /* and a swap */
            t = a;
            a = d;
            d = t;
        }
    }
    return a * 1000 + b * 100 + c * 10 + d;
}

static int reversed(int a, int b, int c, int d, int e, int f)
{
    return a > f ? reversed(f, e, d, c, b, a)
        : a * 100000 + b * 10000 + c * 1000 + d * 100 + e * 10 + f;
}

static int alias(int *p, int *q)
{
    int a;

    a = *p;
    *q = 7;
    return a * 100 + *p * 10 + *q;
}

static int through_char(int x)
{
    int y = x;

    *(unsigned char *)&y = 1;
    return y == x;
}

union pun { long l; unsigned char c[sizeof(long)]; };

static int via_union(void)
{
    union pun u;
    unsigned i;
    int n = 0;

    u.l = 0;
    for (i = 0; i < sizeof(long); i++) {
        u.c[i] = 1;
        if (u.l)
            n++;
        u.l = 0;
    }
    return n == (int)sizeof(long);
}

static int guarded(int n, int d, const int *p)
{
    int i, s = 0;

    for (i = 0; i < n; i++) {
        if (d != 0)
            s += 1000 / d;              /* must not move above the test */
        if (p)
            s += *p;
    }
    return s;
}

static int loads(int *a, int n)
{
    int i, s = 0;

    for (i = 0; i < n; i++) {
        s += a[0];                      /* changes when i is 0 */
        a[i] = i + 5;
    }
    return s;
}

static volatile int port;

static int twice(void)
{
    volatile int local = 3;
    int a;

    port = 1;
    port = 2;
    a = port;
    a += port;
    local++;
    return a * 10 + local;
}

static int dense(int x)
{
    switch (x) {
    case 0: return 5;
    case 1: x += 2; /* fall through */
    case 2: return x * 7;
    case 3: case 4: return 9;
    case 5: return -1;
    case 6: return 12;
    case 7: break;
    case -3: return 44;
    default: return 100;
    }
    return 77;
}

static int constant_switch(int x)
{
    int i, s = 0;

    for (i = -5; i < 10; i++)
        s = s * 3 + dense(i) % 5;
    if (x > 20)                         /* nothing below is ever reached */
        if (x < 10)
            s += dense(99);
    return s + dense(4) + dense(70) + dense(-3);
}

static unsigned narrow(int x)
{
    unsigned char c = (unsigned char)x;
    signed char s = (signed char)(x & 0x7f);
    unsigned short h = (unsigned short)(x * 257);
    short m = (short)-(x & 0x7fff);

    c += 200;
    s = (signed char)(s / 2 - 64);
    h = (unsigned short)(h << 3);
    m = (short)(m >> 1);
    return (unsigned)c + (unsigned)h + (unsigned)(s + 64) + (unsigned)(m < 0);
}

static int compares(double a, double b, unsigned u, int i)
{
    int r = 0;

    r = r * 2 + (a < b);
    r = r * 2 + (a >= b);
    r = r * 2 + !(a < b);
    r = r * 2 + (a != b);
    r = r * 2 + (u - 1 < 5);
    r = r * 2 + (i - 1 < 5);
    r = r * 2 + ((i & 4) != 0);
    r = r * 2 + (u > 0x7fffffff);
    if (!(a > b) && (i < 0 || u == 0))
        r += 1000;
    return r;
}

int main(void)
{
    static int one = 1;
    int a[6], x, i;

    printf("ints %ld\n", many_ints(50));
    printf("doubles %.6f\n", many_doubles(50));
    printf("calls %d\n", calls);
    for (i = 0; i < 8; i++)
        printf("%d%c", rotate(1, 2, 3, 4, i), i == 7 ? '\n' : ' ');
    printf("reversed %d %d\n", reversed(1, 2, 3, 4, 5, 6),
           reversed(6, 5, 4, 3, 2, 1));
    x = 3;
    printf("alias %d", alias(&x, &x));
    x = 3;
    i = 4;
    printf(" %d\n", alias(&x, &i));
    printf("char %d union %d\n", through_char(0), via_union());
    printf("guarded %d %d %d\n", guarded(3, 0, NULL), guarded(3, 7, &one),
           guarded(0, 0, NULL));
    for (i = 0; i < 6; i++)
        a[i] = 100;
    printf("loads %d\n", loads(a, 6));
    printf("volatile %d\n", twice());
    printf("switch %d %d\n", constant_switch(5), dense(7) + dense(1));
    for (i = 0; i < 300; i += 77)
        printf("%u%c", narrow(i), i == 231 ? '\n' : ' ');
    printf("compares %d %d %d\n", compares(1.0, 2.0, 0, 5),
           compares(2.0, 2.0, 3, -1), compares(3.0, 2.0, 0x80000000, 6));
    return 0;
}
