/* Initializers: elided braces, partial, nested, strings, unions, bit-fields. */
#include <stdio.h>
#include <string.h>
#define N(a) ((int)(sizeof(a) / sizeof(a)[0]))
static void ints(const char *n, const void *p, int k) { const int *q = p; printf("%s:", n); while (k--) printf(" %d", *q++); putchar('\n'); }
#define INTS(o) ints(#o, &o, (int)(sizeof(o) / sizeof(int)))
struct p { int x, y; }; struct n { int a; struct p p[2]; int b[3]; int z; }; struct str { char s[4]; char *p; int n; };
union u { int i; char c[8]; double d; }; struct wu { int a; union u u; int b; };
struct bf { unsigned a : 4; int : 4; int b : 8; unsigned c : 16; int d; };
#define TESTS(pre) \
    pre int full[2][3] = { { 1, 2, 3 }, { 4, 5, 6 } }; pre int flat[2][3] = { 1, 2, 3, 4, 5, 6 }; pre int part[2][3] = { { 1 }, { 4 } }; \
    pre int flat4[2][3] = { 1, 2, 3, 4 }; pre int open[][2] = { { 1 }, 2, 3, { 4, 5 }, 6 }; pre int three[2][2][2] = { { { 1 }, { 2, 3 } }, { { 4 } } }; \
    pre int three2[2][2][2] = { { 1, 2, 3 }, { 4 } }; pre int three3[][2][2] = { 1, 2, 3, 4, 5 }; pre int scal = { 7 }; pre int one[] = { 9, }; \
    pre struct p p1 = { 1 }; pre struct p pa[3] = { 1, 2, { 3 }, 5, 6 }; pre struct n n1 = { 1, { { 2, 3 }, { 4, 5 } }, { 6, 7, 8 }, 9 }; \
    pre struct n n2 = { 1, 2, 3, 4, 5, 6, 7, 8, 9 }; pre struct n n3 = { 1, { 2, 3, 4 }, { 6 }, 9 }; pre struct n n4 = { 1, { { 2 }, 4 }, 6 }; \
    pre struct n na[2] = { { 1, 2 }, { 3, { { 4 } }, { 5 } } }; pre struct n nb[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, { 11 } }; \
    pre char s1[] = "abc"; pre char s2[5] = "abc"; pre char s3[3] = "abc"; pre char s4[] = { "xyz" }; pre char s5[] = { 'a', 'b' }; pre char s6[2][4] = { "ab", "cde" }; \
    pre char s7[][4] = { "ab", { 'x' }, 'c', 'd', 0, 0, { "q" } }; pre char s8[4] = ""; pre signed char s9[] = "s"; pre unsigned char s10[] = "\377\1"; \
    pre struct str st[] = { { "abc", "def", 1 }, { "ab", "gh", 2 }, "abcd", "ij", 3, { { 'a', 'b' }, 0 } }; \
    pre union u u1 = { 0x41424344 }; pre struct wu w1 = { 1, { 2 }, 3 }; pre struct wu w2[2] = { 1, 2, 3, 4, 5, 6 }; pre struct bf bf = { 3, -2, 65535, 4 }; pre struct bf bf2 = { 1, 2 }; \
    pre double dd[3] = { 1, 2.5f, 'a' }; pre float ff[2] = { 1 / 2, 1 / 2.0 }; pre char *names[3] = { "one", "two" }; pre long ll[3] = { -1, 4294967295u, 0xffffffffu + 1 }; pre unsigned char uc[2] = { 258, -1 };
#define SHOW \
    INTS(full); INTS(flat); INTS(part); INTS(flat4); INTS(open); INTS(three); INTS(three2); INTS(three3); INTS(scal); INTS(one); INTS(p1); INTS(pa); INTS(n1); INTS(n2); INTS(n3); INTS(n4); INTS(na); INTS(nb); \
    printf("%d %d %d %d %d %d %d\n", N(s1), N(s4), N(s5), N(s7), N(s9), N(s10), N(st)); \
    printf("%s %s %.3s %s %.2s %s %s\n", s1, s2, s3, s4, s5, s6[0], s6[1]); \
    printf("%s %s %s %s|%s|%d %d %d %s\n", s7[0], s7[1], s7[2], s7[3], s8, s2[4], s10[0], s8[3], (const char *)s9); \
    { int i; for (i = 0; i < 4; i++) printf("%.4s %s %d|", st[i].s, st[i].p ? st[i].p : "null", st[i].n); putchar('\n'); } \
    printf("%x %d %d %d %d %d %d\n", u1.i, w1.a, w1.u.i, w1.b, w2[1].a, w2[1].u.i, w2[1].b); printf("%d %d %d %d %d %d %d %d\n", bf.a, bf.b, bf.c, bf.d, bf2.a, bf2.b, bf2.c, bf2.d); \
    printf("%g %g %g %g %g %s %s %d %ld %ld %ld %d %d\n", dd[0], dd[1], dd[2], ff[0], ff[1], names[0], names[1], names[2] == 0, ll[0], ll[1], ll[2], uc[0], uc[1]);
TESTS(static)
static void file_scope(void) { SHOW }
static void local_static(void) { TESTS(static) SHOW }
static void dirty(void) { volatile char junk[3000]; int i; for (i = 0; i < 3000; i++) junk[i] = 0x5a; }
static void automatic(void) { TESTS(auto) SHOW }
static void constant(void) { TESTS(const) SHOW }
int main(void)
{
    file_scope(); puts("--"); local_static(); puts("--"); dirty(); automatic(); puts("--"); dirty(); constant();
    return 0;
}
