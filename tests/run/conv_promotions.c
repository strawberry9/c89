/* Integral promotions (value preserving) and usual arithmetic conversions. */
#include <stdio.h>
#define SGN(e) (((e) * 0 - 1) < 0 ? "s" : "u")
#define T(e) printf("%s: %d%s\n", #e, (int)sizeof(e), SGN(e))
#define FT(e) printf("%s: %d%s\n", #e, (int)sizeof(e), ((e) * 0 + 1) / 2 != 0 ? "f" : "i")
#define I(e) printf("%s = %ld\n", #e, (long)(e))
int main(void)
{
    char c = 1; signed char sc = -1; unsigned char uc = 255;
    short s = -1; unsigned short us = 65535;
    int i = -1; unsigned u = 1; long l = -1; unsigned long ul = 1;
    float f = 1; double d = 1; long double ld = 1;
    struct { unsigned b3 : 3; int s3 : 3; unsigned b31 : 31; unsigned b32 : 32; int s32 : 32; } bf;
    bf.b3 = 7; bf.s3 = -1; bf.b31 = 1; bf.b32 = 1; bf.s32 = -1;
    T(+c); T(+sc); T(+uc); T(+s); T(+us); T(+i); T(+u); T(+l); T(+ul);
    T(-uc); T(~uc); T(~us); T(uc + uc); T(us * uc == 1); T(us + sc);
    T(c << 1L); T(us >> 1u); T(l << 1); T(1 << l * 0); T(u << 1L);
    T(i + u); T(i + l); T(u + l); T(l + ul); T(i + ul); T(us + u);
    T(uc ? uc : us); T(i ? u : i); T(i ? 1 : 1L); T(i ? 1u : -1L);
    T(+bf.b3); T(+bf.s3); T(+bf.b31); T(+bf.b32); T(+bf.s32); T(bf.b31 + bf.b32);
    T(!ul); T(ul == ul); T(ul && l); T((i, ul)); T((c = 3) + 0);
    FT(f + 1); FT(f * f); FT(+f); FT(-f); FT(f + d); FT(d + ld); FT(i + f); FT(ul + f);
    FT(l + d); FT(ld * c); FT(i ? 1 : 1.0f); FT(i ? f : d); FT(i ? c : ld);
    printf("%d %d %d\n", (int)sizeof(uc), (int)sizeof((uc)), (int)sizeof(uc++));
    printf("%d %d %d\n", (int)sizeof(uc = i), (int)sizeof((char)i), (int)sizeof(uc, us));
    I(sc < uc); I(uc - 256 < 0); I(us + 1 > us); I(-us < 0); I(~uc); I(~uc < 0);
    I(i < u); I(s < us); I(l < u); I(l < (long)ul); I(l < ul); I(sc == (unsigned char)255);
    I(uc << 24 >> 28 == uc >> 4 || 1); I((unsigned char)~uc); I((uc << 4) + 0);
    I(bf.b3 - 8 < 0); I(bf.b31 - 2 < 0); I(bf.b32 - 2 < 0); I(bf.s3);
    I(-1 < (unsigned char)1); I(-1 < (unsigned short)1); I(-1 < 1u); I(-1L < 1u); I(-1L < 1ul);
    I((i ? -1 : 0u) > 0); I((i ? -1 : 0u) == 4294967295u);
    I((signed char)-1 == (unsigned char)255);
    return 0;
}
