/* printf: every flag, width and precision combination for the integral conversions. */
#include <stdio.h>
#include <limits.h>
#include <string.h>
static const char *const flags[] = { "", "-", "+", " ", "0", "-+", "- ", "+0", " 0", "+ ", "-0" };
static const char *const uflags[] = { "", "-", "#", "0", "-#", "#0", "-#0" };
static const char *const sizes[] = { "", "1", "7", "14", ".0", ".", ".1", ".5", "9.0", "10.4", "4.10", "2.2" };
#define N(a) ((int)(sizeof a / sizeof *a))
int main(void)
{
    static const int iv[] = { 0, 1, -1, 42, -12345, INT_MAX, INT_MIN };
    static const long lv[] = { 0, -7, 4294967296L, LONG_MAX, LONG_MIN };
    static const unsigned uv[] = { 0, 8, 255, UINT_MAX };
    static const unsigned long ulv[] = { 0, 4095, ULONG_MAX };
    char f[32], buf[200]; int i, j, k, n; const char *c;
    for (i = 0; i < N(flags); i++) for (j = 0; j < N(sizes); j++) {
        sprintf(f, "[%%%s%sd]", flags[i], sizes[j]);
        printf("%s", f);
        for (k = 0; k < N(iv); k++) { n = sprintf(buf, f, iv[k]); printf("%s%s", buf, n == (int)strlen(buf) ? "" : "BAD COUNT"); }
        sprintf(f, "[%%%s%sli]", flags[i], sizes[j]);
        for (k = 0; k < N(lv); k++) printf(f, lv[k]);
        sprintf(f, "[%%%s%shd]", flags[i], sizes[j]);
        printf(f, -32768); printf(f, 77);
        putchar('\n');
    }
    for (c = "uoxX"; *c; c++) for (i = 0; i < N(uflags); i++) for (j = 0; j < N(sizes); j++) {
        if (*c == 'u' && strchr(uflags[i], '#')) continue;
        sprintf(f, "[%%%s%s%c]", uflags[i], sizes[j], *c);
        printf("%s", f);
        for (k = 0; k < N(uv); k++) printf(f, uv[k]);
        sprintf(f, "[%%%s%sl%c]", uflags[i], sizes[j], *c);
        for (k = 0; k < N(ulv); k++) printf(f, ulv[k]);
        sprintf(f, "[%%%s%sh%c]", uflags[i], sizes[j], *c);
        printf(f, 65535); printf(f, 9);
        putchar('\n');
    }
    /* conversion of the h argument back to short */
    printf("%hd %hu %hx %ho %hi\n", 65535, -1, 0x12345, 65536 + 8, 40000);
    printf("%s|%d|%i\n", "end", -0, 7);
    return 0;
}
