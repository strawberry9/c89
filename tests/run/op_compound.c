/* Compound assignment and ++/-- for all types, including mixed operand types. */
#include <stdio.h>
#define OPS(T, init, F, C) do { T x = init; int n = 3; long l = -2; unsigned char uc = 5; \
    printf(#T ": "); \
    printf(F " ", (C)(x += n)); printf(F " ", (C)(x -= l)); printf(F " ", (C)(x *= uc)); \
    printf(F " ", (C)(x /= n)); printf(F " ", (C)(x++)); printf(F " ", (C)(++x)); \
    printf(F " ", (C)(x--)); printf(F " ", (C)(--x)); printf(F " ", (C)(x += 1.75)); \
    printf(F " ", (C)(x *= 0.5f)); printf(F "\n", (C)x); } while (0)
#define BITS(T, init, F, C) do { T x = init; int n = 2; long l = 0x7ffffffffL; \
    printf(#T ": "); \
    printf(F " ", (C)(x <<= n)); printf(F " ", (C)(x >>= 1)); printf(F " ", (C)(x |= 0x55)); \
    printf(F " ", (C)(x &= l)); printf(F " ", (C)(x ^= 0xff)); printf(F " ", (C)(x %= 37)); \
    printf(F "\n", (C)x); } while (0)
static int calls;
static int arr[4] = { 10, 20, 30, 40 };
static int *next(void) { calls++; return &arr[calls]; }
static int idx(void) { calls++; return 0; }
struct s { signed char c; short s; double d; unsigned long ul; int *p; } st = { 1, 2, 3.5, 4, arr };
int main(void)
{
    struct s *sp = &st;
    int i, *ip; double *dp, da[3]; char *cp, buf[] = "abcdef"; short (*row)[2], sh[3][2];
    long double ld = 0.5L;
    OPS(char, 10, "%d", int); OPS(signed char, -10, "%d", int); OPS(unsigned char, 10, "%d", int);
    OPS(short, 1000, "%d", int); OPS(unsigned short, 1000, "%u", unsigned); OPS(int, -70000, "%d", int);
    OPS(unsigned, 70000, "%u", unsigned); OPS(long, 5000000000L, "%ld", long);
    OPS(unsigned long, 9000000000ul, "%lu", unsigned long);
    OPS(float, 1.5f, "%g", double); OPS(double, 1.5, "%g", double); OPS(long double, 1.5L, "%Lg", long double);
    BITS(char, 100, "%d", int); BITS(signed char, -100, "%d", int); BITS(unsigned char, 200, "%d", int);
    BITS(short, 30000, "%d", int); BITS(unsigned short, 60000, "%d", int); BITS(int, 123456, "%d", int);
    BITS(unsigned, 0xdeadbeefu, "%u", unsigned); BITS(long, 123456789012L, "%ld", long);
    BITS(unsigned long, 0xdeadbeefcafeul, "%lu", unsigned long);
    /* the left operand is evaluated once */
    *next() += 5; ++*next(); (*next())--;
    printf("%d %d %d %d calls %d\n", arr[0], arr[1], arr[2], arr[3], calls);
    arr[idx()] <<= 2; arr[idx()]++;
    printf("%d calls %d\n", arr[0], calls);
    /* members */
    sp->c += 126; sp->s *= -5; sp->d /= 2; sp->ul -= 5; sp->p += 2; ++sp->p; sp->p--;
    printf("%d %d %g %lu %d\n", st.c, st.s, st.d, st.ul, (int)(st.p - arr));
    st.d++; --st.d; st.d -= 1; printf("%g\n", st.d);
    /* pointers scale */
    ip = arr; i = 1; ip += i; ip++; printf("%d ", *ip); ip -= 2L; printf("%d ", *ip++); printf("%d\n", *ip--);
    dp = da; da[0] = 1; da[1] = 2; da[2] = 3; dp += (char)2; printf("%g ", *dp--); printf("%g\n", *dp);
    cp = buf; cp += 3; *cp++ = 'X'; *++cp = 'Y'; puts(buf); printf("%d\n", (int)(cp - buf));
    for (i = 0; i < 6; i++) sh[i / 2][i % 2] = i;
    row = sh; row++; printf("%d ", (*row)[1]); row += 1; printf("%d %d\n", row[0][0], row[-2][1]);
    /* value is that of the left operand after the assignment */
    { char c; int r = (c = 300); printf("%d\n", r); r = (c += 100); printf("%d\n", r); }
    { unsigned char c = 250; int r = c++; printf("%d %d\n", r, c); r = c += 10; printf("%d\n", r); }
    { float f; double d = (f = 0.1); printf("%d\n", d == 0.1f); }
    { int a = 7, b = 2, r; r = a += b -= 0 + 2 - 3; printf("%d %d %d\n", r, a, b); }
    ld += 1; ld *= 3; printf("%Lg %Lg\n", ld++, (long double)2);
    { int k = 5; k -= -k; k *= k + 1; k /= 1 + 1; printf("%d\n", k); }
    { int neg = -7; neg /= 2; printf("%d ", neg); neg = -7; neg >>= 1; printf("%d ", neg); neg = -7; neg %= 4u; printf("%d\n", neg); }
    { short sx = -1; sx >>= 3; printf("%d ", sx); sx = -1; sx /= 2u; printf("%d ", sx); sx = -8; sx >>= 2L; printf("%d\n", sx); }
    { register int r = 3; r <<= r; r ^= 1; printf("%d\n", r); }
    { volatile int v = 3; v += 4; v++; printf("%d\n", v); }
    return 0;
}
