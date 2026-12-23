/* Conversions between all integral types, through variables and constants. */
#include <stdio.h>
static long vals[] = { 0, 1, -1, 127, 128, 255, 256, -128, -129, 32767, 32768, 65535, 65536,
    -32768L, -32769L, 2147483647L, 2147483648L, 4294967295L, 4294967296L, -2147483647L - 1,
    0x123456789abcdefL, -0x123456789abcdefL, 9223372036854775807L };
#define N (sizeof vals / sizeof vals[0])
#define ROW(T) printf(" %ld", (long)(T)v)
static signed char fsc(long v) { return v; }
static unsigned char fuc(long v) { return v; }
static short fs(long v) { return v; }
static unsigned short fus(long v) { return v; }
static int fi(long v) { return v; }
static unsigned fu(long v) { return v; }
static long widen(signed char a, unsigned char b, short c, unsigned short d, int e, unsigned f)
{
    return a + b * 3L + c * 5L + d * 7L + e * 11L + f * 13L;
}
int main(void)
{
    unsigned i;
    for (i = 0; i < N; i++) {
        long v = vals[i];
        signed char sc; unsigned char uc; short s; unsigned short us; int n; unsigned u;
        unsigned long ul;
        printf("%ld:", v);
        ROW(char); ROW(signed char); ROW(unsigned char); ROW(short); ROW(unsigned short);
        ROW(int); ROW(unsigned);
        sc = v; uc = v; s = v; us = v; n = v; u = v; ul = v;
        if (sc != (signed char)v || uc != (unsigned char)v || s != (short)v ||
            us != (unsigned short)v || n != (int)v || u != (unsigned)v || ul != (unsigned long)v)
            printf(" MISMATCH");
        if (fsc(v) != sc || fuc(v) != uc || fs(v) != s || fus(v) != us || fi(v) != n || fu(v) != u)
            printf(" RETMISMATCH");
        printf(" %lu %ld\n", ul, widen(v, v, v, v, v, v));
        /* narrow, then widen through a different signedness */
        printf("  %ld %ld %ld %ld %lu %lu %lu\n", (long)(unsigned)sc, (long)(unsigned short)sc,
            (long)(int)us, (long)(short)us, (unsigned long)sc, (unsigned long)n, (unsigned long)u);
    }
    printf("%ld %ld %ld\n", (long)(char)200, (long)(unsigned char)-1, (long)(short)40000);
    printf("%lu %ld %ld\n", (unsigned long)-1, (long)(unsigned)-1, (long)(int)4294967295u);
    return 0;
}
