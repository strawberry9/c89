/* switch: dense, sparse, nested, fall through, promotions, Duff's device. */
#include <stdio.h>
static int dense(int n) { switch (n) { case 0: return 10; case 1: return 11; case 2: case 3: return 12; case 4: n = 40; case 5: n++; break; case 6: return 16; case 7: return 17; case 8: break; case 9: return 19; default: return -1; } return n; }
static int sparse(long n) { switch (n) { case -2147483647L - 1: return 1; case 1000000: return 2; case 0x100000000L: return 3; case -5: return 4; case 7: return 5; case 9223372036854775807L: return 6; } return 0; }
static int uc(unsigned char c) { switch (c) { case 255: return 1; case 'a': return 2; case 'z' + 1: return 3; case -1: return 4; default: return 0; } }
static int sc(char c) { switch (c) { case 255: return 1; case -1: return 2; case '\200': return 3; } return 0; }
static int us(unsigned u) { switch (u) { case -1: return 1; case 0x80000000: return 2; case 0: return 3; } return 0; }
static int ul(unsigned long u) { switch (u) { case -1: return 1; case 1ul << 63: return 2; case 4294967295u: return 3; } return 0; }
static int narrow(int n) { switch (n) { case 0x100000001L: return 1; case 2: return 2; } return 0; }
static void duff(char *to, const char *from, int count) { int n = (count + 7) / 8; switch (count % 8) { case 0: do { *to++ = *from++; case 7: *to++ = *from++; case 6: *to++ = *from++; case 5: *to++ = *from++; case 4: *to++ = *from++; case 3: *to++ = *from++; case 2: *to++ = *from++; case 1: *to++ = *from++; } while (--n > 0); } }
static int nested(int a, int b) { int r = 0; switch (a) { case 1: switch (b) { case 1: r += 1; break; default: r += 2; case 9: r += 4; } r += 8; case 2: r += 16; break; default: { int i; for (i = 0; i < 5; i++) { switch (i) { case 1: continue; case 3: break; default: r += 100; } if (i == 3) break; r += 1000; } } } return r; }
static int defmid(int n) { int r = 0; switch (n) { case 1: r += 1; default: r += 10; case 2: r += 100; break; case 3: r += 1000; } return r; }
static int odd(int n) { int r = 0; switch (n) case 5: r = 1; switch (n) { } switch (n) default: r += 2; switch (n) { r = 99; { case 6: r += 4; } if (0) { case 7: r += 8; } else r += 16; } return r; }
static int once(int *p) { switch ((*p)++) { case 1: return 1; case 2: return 2; case 3: return 3; } return 0; }
static int inloop(void) { int i = 0, s = 0; while (1) { switch (i++) { case 4: goto out; case 2: continue; default: s += i; } s *= 2; } out: return s; }
int main(void)
{
    int i, j; char buf[40]; static const long ls[] = { -2147483647L - 1, 1000000, 0x100000000L, -5, 7, 9223372036854775807L, 0, 8, 4294967291L };
    for (i = -1; i < 11; i++) printf("%d ", dense(i)); putchar('\n');
    for (i = 0; i < (int)(sizeof ls / sizeof *ls); i++) printf("%d ", sparse(ls[i])); putchar('\n');
    printf("%d %d %d %d\n", uc(255), uc('a'), uc('{'), uc(0)); printf("%d %d %d\n", sc(-1), sc(-128), sc(1)); printf("%d %d %d %d\n", us(4294967295u), us(2147483648u), us(0), us(1)); printf("%d %d %d %d\n", ul(~0ul), ul(1ul << 63), ul(4294967295u), ul(1)); printf("%d %d %d\n", narrow(1), narrow(2), narrow(3));
    for (i = 1; i <= 26; i += 5) { for (j = 0; j < 40; j++) buf[j] = 0; duff(buf, "abcdefghijklmnopqrstuvwxyz", i); puts(buf); }
    printf("%d %d %d %d %d\n", nested(1, 1), nested(1, 5), nested(1, 9), nested(2, 0), nested(3, 0)); printf("%d %d %d %d\n", defmid(1), defmid(2), defmid(3), defmid(4)); printf("%d %d %d %d\n", odd(5), odd(6), odd(7), odd(8));
    i = 2; printf("%d ", once(&i)); printf("%d\n", i); printf("%d\n", inloop());
    return 0;
}
