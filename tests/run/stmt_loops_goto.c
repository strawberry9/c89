/* Loops, break/continue, goto in and out of blocks, dangling else, empty statements. */
#include <stdio.h>
static int collatz(int n) { int c = 0; while (n != 1) { n = n % 2 ? 3 * n + 1 : n / 2; c++; } return c; }
static int gcd(int a, int b) { loop: if (!b) return a; { int t = a % b; a = b; b = t; goto loop; } }
static int dang(int a, int b) { if (a) if (b) return 1; else return 2; return 3; }
static int dang2(int a, int b) { if (a) { if (b) return 1; } else return 2; return 3; }
static int chain(int n) { if (n < 0) return -1; else if (n == 0) return 0; else if (n < 10) return 1; else return 2; }
static int into(int skip) { int s = 0, i = 5; if (skip) goto mid; for (i = 0; i < 10; i++) { s += 100; mid: s += i; if (s > 1000) break; } return s; }
static int multi(void) { int i, j, k, c = 0; for (i = 0; i < 5; i++) for (j = 0; j < 5; j++) for (k = 0; k < 5; k++) { if (i * j * k == 24) goto done; c++; } done: return c * 1000 + i * 100 + j * 10 + k; }
static int back(void) { int n = 0; again: n++; if (n < 5) goto again; else if (n < 8) { n += 2; goto again; } return n; }
static int dowh(void) { int i = 0, n = 0; do { i++; if (i == 3) continue; if (i > 6) break; n += i; } while (i < 10); do n++; while (0); do ; while (n++ < 25); return n; }
static int forms(void) { int i = 0, s = 0; for (;;) { if (i++ > 3) break; s += i; } for (; i < 10;) i++; for (i = 0; i < 3; ) s += i++; for (i = 5; i--; ) s += i; while (i++ < 2) ; for (i = 0; ; i++) { if (i == 2) continue; if (i == 4) break; s += 10; } return s * 100 + i; }
static int consts(void) { int s = 0; if (0) { s = 1; in: s += 2; } else s += 4; if (s == 4) goto in; while (0) s = 99; if (1) s += 8; else s = 98; for (; 0; ) s = 97; return s; }
static int fwd(int n) { switch (n) { case 0: goto a; case 1: goto b; default: goto c; } a: n += 10; b: n += 20; c: d: e: n += 30; if (n > 1000) { goto d; goto e; } return n; }
static unsigned fact(unsigned n) { return n ? n * fact(n - 1) : 1; } static int ack(int m, int n) { return m == 0 ? n + 1 : n == 0 ? ack(m - 1, 1) : ack(m - 1, ack(m, n - 1)); }
static int even(int n); static int oddr(int n) { return n == 0 ? 0 : even(n - 1); } static int even(int n) { return n == 0 ? 1 : oddr(n - 1); }
int main(void)
{
    double d; float f; unsigned long l; unsigned char c; char *p; int n = 0; ;;
    printf("%d %d\n", collatz(27), gcd(1071, 462)); printf("%d %d %d\n", dang(1, 1), dang(1, 0), dang(0, 0)); printf("%d %d %d\n", dang2(1, 1), dang2(1, 0), dang2(0, 0)); printf("%d %d %d %d\n", chain(-5), chain(0), chain(5), chain(50));
    printf("%d %d %d %d %d %d %d\n", into(0), into(1), multi(), back(), dowh(), forms(), consts()); printf("%d %d %d\n", fwd(0), fwd(1), fwd(2)); printf("%u %d %d %d\n", fact(10), ack(2, 3), even(10), even(7));
    for (d = 0; d < 1; d += 0.125) n++; for (f = 3; f; f--) n++; for (l = 1; l; l <<= 1) n++; for (c = 250; c; c++) n++; for (p = "count"; *p; p++) n++; printf("%d\n", n); while (n --> 80) putchar('.'); putchar('\n');
    {} { { ; } } { int n = 4; while (n) { int n = 1; n--; if (!n) break; } printf("%d\n", n); }
    return 0;
}
