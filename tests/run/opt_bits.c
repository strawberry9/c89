/* A double seen as the integer with the same bits, through unions and
 * pointers, in the ways an optimizer may turn into register moves. */
#include <stdio.h>

typedef union { double d; unsigned long u; long l; unsigned char c[8]; } Bits;

static unsigned long bits(double d)
{
    Bits b;

    b.d = d;
    return b.u;
}

static double from(unsigned long u)
{
    Bits b;

    b.u = u;
    return b.d;
}

static double twice(double x)           /* there and back in one object */
{
    Bits b;

    b.d = x;
    b.u += 1UL << 52;
    b.d += 1.0;
    b.u ^= 1UL << 63;
    return b.d;
}

static double joined(int c, double x, unsigned long u)
{
    Bits b;

    if (c)
        b.d = x;
    else
        b.u = u;
    if (c & 2)
        b.l++;
    return b.d;
}

static unsigned long loop(double x, int n)
{
    Bits b;
    unsigned long h = 0;
    int i;

    b.d = x;
    for (i = 0; i < n; i++) {
        h = h * 31 + (b.u >> 44);
        if (i % 3 == 0)
            b.u += 12345678901UL;
        else
            b.d = b.d * 1.5 - i;
    }
    return h ^ b.u;
}

static int bytes(double x)              /* parts: must stay in memory */
{
    Bits b;

    b.d = x;
    b.c[7] ^= 0x80;
    return b.d == -x && b.c[6] == (b.u >> 48 & 255);
}

static double pointer(double x)
{
    long l;

    l = *(long *)&x;
    l &= 0x7fffffffffffffffL;
    *(long *)&x = l;
    return x;
}

static double many(double a, double b, double c, double d)
{
    Bits p, q, r, s;
    int i;

    p.d = a; q.d = b; r.d = c; s.d = d;
    for (i = 0; i < 20; i++) {
        p.u ^= q.u & 0xffff;
        q.d += p.d;
        r.u ^= s.u & 0xffffff;
        s.d -= r.d + from(bits(q.d) & ~255UL);
        printf("%s", i == 19 ? "\n" : i % 5 ? "" : "."); /* spills all */
    }
    return p.d + q.d + r.d + s.d;
}

static double constants(int k)
{
    Bits a, b, z, n;

    a.u = 0x3ff8000000000000UL;
    b.d = -2.0;
    z.u = 1UL << 63;
    n.u = 0x7ff8000000000000UL;
    printf("%lx %d %d %lx\n", b.u, z.d == 0.0, n.d != n.d, bits(-z.d));
    return k ? a.d : z.d;
}

int main(void)
{
    static const double t[] = {0.0, 1.0, -1.5, 1e300, 5e-324, -0.1};
    volatile double v = -0.0;
    int i;

    for (i = 0; i < 6; i++)
        printf("%lx %.17g %.17g %lx %d %.17g\n", bits(t[i]),
               from(bits(t[i])), twice(t[i]), loop(t[i], 20 + i),
               bytes(t[i]), pointer(t[i]));
    for (i = 0; i < 4; i++)
        printf("%.17g\n", joined(i, 2.5, 0x4000000000000000UL));
    printf("%.17g\n", many(1.25, 3e5, -7.0, 1e-3));
    printf("%g %g\n", constants(1), constants(0));
    printf("%lx %lx\n", bits(v), bits(from(bits(v))));
    printf("%lx\n", bits(from(0x7ff8000000000123UL)));
    return 0;
}
