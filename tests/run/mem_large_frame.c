/* Frames larger than a page, large objects and offsets, many locals. */
#include <stdio.h>
#include <string.h>
struct huge { char pad[70000]; int tail; }; static struct huge gh; static char zero[300000]; static int grid[300][300];
static int use(char *p, int n) { int i, s = 0; for (i = 0; i < n; i += 997) { p[i] = i; s += p[i]; } return s; }
static struct huge ret(int n) { struct huge h; memset(h.pad, n, sizeof h.pad); h.tail = n * 2; return h; }
static int byval(int a, struct huge h, int b) { h.tail += a + b; return h.tail + h.pad[69999]; }
static int deep(int n) { char buf[5000]; int k = n; buf[0] = n; buf[4999] = n + 1; if (n == 0) return 0; return deep(n - 1) + buf[0] + buf[4999] - k; }
static long locals(int seed) { long a = seed, b = a + 1, c = b * 2, d = c - a, e = d ^ b, f = e + c, g = f * 3, h = g - d, i = h + e, j = i * a, k = j + b, l = k - c, m = l ^ d, n = m + f, o = n - g, p = o * 2, q = p + h, r = q - i, s = r + j, t = s ^ k; double x = a, y = x * 1.5, z = y + b; char big[9000]; big[8999] = 1; big[(int)a] = 2; return (a + (b - (c + (d - (e + (f - (g + (h - (i + (j - (k + (l - (m + (n - (o + (p - (q + (r - (s + t))))))))))))))))))) + (long)(x + y + z) + big[8999] + big[(int)a]; }
int main(void)
{
    char big[100000]; int arr[20000], i; long sum = 0; struct huge h; char last = 'L';
    printf("%d\n", use(big, 100000)); for (i = 0; i < 20000; i++) arr[i] = i; for (i = 0; i < 20000; i++) sum += arr[i]; printf("%ld %c\n", sum, last);
    h = ret(3); printf("%d %d %d\n", h.tail, h.pad[0], h.pad[69999]); gh = h; gh.tail++; printf("%d %d\n", byval(1, gh, 2), gh.tail); printf("%d\n", deep(100)); printf("%ld\n", locals(7)); for (i = 0; i < 300; i++) grid[i][299 - i] = i; sum = 0; for (i = 0; i < 300; i++) sum += grid[i][299 - i] * (i & 1 ? -1 : 1); printf("%ld %d\n", sum, zero[299999]); printf("%d\n", ret(5).tail);
    return 0;
}
