/* Implementation-defined choices that are to match gcc on x86-64 Linux. */
#include <stdio.h>
#include <limits.h>
#include <float.h>
#include <stddef.h>
#define I(e) printf("%s = %ld\n", #e, (long)(e))
enum pos { P0, P1 }; enum neg { N0 = -1, N1 };
struct s1 { char c; long l; char d; }; struct s2 { char a[3]; short b; char c; }; struct s3 { long double x; char c; }; struct s4 { char c; struct s2 s; int i; };
union u1 { char c[5]; int i; }; union u2 { long double l; char c; }; struct s5 { char c; double d; float f; }; struct s6 { char c[7]; }; struct s7 { struct s6 a; short s; };
struct al_c { char c; char t; }; struct al_s { char c; short t; }; struct al_i { char c; int t; }; struct al_l { char c; long t; }; struct al_f { char c; float t; }; struct al_d { char c; double t; }; struct al_ld { char c; long double t; }; struct al_p { char c; char *t; };
int main(void)
{
    I(CHAR_BIT); I(CHAR_MIN); I(CHAR_MAX); I(SCHAR_MIN); I(UCHAR_MAX); I(SHRT_MIN); I(SHRT_MAX); I(USHRT_MAX); I(INT_MIN); I(INT_MAX); I(UINT_MAX); I(LONG_MIN); I(LONG_MAX); I(ULONG_MAX == ~0ul); I(MB_LEN_MAX >= 1);
    I(sizeof(char)); I(sizeof(short)); I(sizeof(int)); I(sizeof(long)); I(sizeof(float)); I(sizeof(double)); I(sizeof(long double)); I(sizeof(void *)); I(sizeof(int (*)(void))); I(sizeof(enum pos)); I(sizeof(size_t)); I(sizeof(ptrdiff_t)); I(sizeof(wchar_t));
    I(offsetof(struct al_c, t)); I(offsetof(struct al_s, t)); I(offsetof(struct al_i, t)); I(offsetof(struct al_l, t)); I(offsetof(struct al_f, t)); I(offsetof(struct al_d, t)); I(offsetof(struct al_ld, t)); I(offsetof(struct al_p, t));
    I(sizeof(struct s1)); I(sizeof(struct s2)); I(sizeof(struct s3)); I(sizeof(struct s4)); I(sizeof(struct s5)); I(sizeof(struct s6)); I(sizeof(struct s7)); I(sizeof(union u1)); I(sizeof(union u2)); I(offsetof(struct s4, s.b)); I(offsetof(struct s7, s));
    I((enum neg)-1 < 0); I((char)-1 < 0); I((wchar_t)-1 < 0); I((size_t)-1 > 0); I((ptrdiff_t)-1 < 0);
    I(-7 / 2); I(-7 % 2); I(-7 >> 1); I((signed char)200); I((short)100000); I((int)3000000000u); I('ab'); I('\377'); I('abcd');
    I(FLT_RADIX); I(FLT_MANT_DIG); I(DBL_MANT_DIG); I(LDBL_MANT_DIG); I(FLT_MAX_EXP); I(DBL_MAX_EXP); I(LDBL_MAX_EXP); I(DBL_MIN_EXP); I(DBL_MAX_10_EXP); I(LDBL_MIN_10_EXP); I(FLT_ROUNDS);
    return 0;
}
