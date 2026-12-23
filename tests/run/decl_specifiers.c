/* All orders and spellings of type specifiers; qualifiers; implicit int. */
#include <stdio.h>
#define S(T) printf("%s %d %s\n", #T, (int)sizeof(T), (T)-1 < (T)0 ? "s" : "u")
long unsigned int static a = 1; int long b = 2; short signed const int c = -3; unsigned d = 4; volatile const e = 5;
int unsigned extern f; int unsigned f = 6; double long g = 7; const char static *h = "8"; char signed i = -9; char unsigned j = 250;
static k = 10; extern l; int l = 11; unsigned static short m = 65535; const *n = &k; int typedef T; T o = 12; const T typedef CT; CT p = 13;
struct q { int x; } const q = { 14 }; enum r { R1 = 15 } static r = R1; const union { int a; } typedef U; U u = { 16 };
long const volatile unsigned lcvu = 17;
main()
{
    auto w = 18; register y = 19; static z = 20; const aa = 21; auto short bb = 22; register char cc = 23; signed dd = -24; long ee = 25;
    volatile ff; signed long int gg = -26; const signed hh = -27; static struct q const *const qq = &q;
    S(char); S(signed char); S(char unsigned); S(short); S(short int); S(signed short); S(int signed short); S(unsigned short int); S(int unsigned short);
    S(int); S(signed); S(signed int); S(unsigned); S(unsigned int); S(long); S(long int); S(signed long); S(long signed int); S(int long unsigned); S(unsigned long);
    S(float); S(double); S(long double); S(double long); S(const int); S(int const volatile);
    ff = 28;
    printf("%lu %ld %d %u %d %u %Lg %s %d %d\n", a, b, c, d, e, f, g, h, i, j);
    printf("%d %d %d %d %d %d %d %d %d %lu\n", k, l, m, *n, o, p, q.x, (int)r, u.a, lcvu);
    printf("%d %d %d %d %d %d %d %ld %d %ld %d %d\n", w, y, z, aa, bb, cc, dd, ee, ff, gg, hh, qq->x);
    return 0;
}
