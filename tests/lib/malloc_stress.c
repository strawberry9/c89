/* malloc, calloc, realloc, free under random load; alignment, contents, huge requests. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define SLOTS 500
static struct { unsigned char *p; size_t n; unsigned char tag; } s[SLOTS]; static unsigned long seed = 42; static unsigned rnd(void) { seed = seed * 6364136223846793005ul + 1442695040888963407ul; return (unsigned)(seed >> 33); }
static int check(int i, size_t n) { size_t k; for (k = 0; k < n; k++) if (s[i].p[k] != s[i].tag) return 0; return 1; }
int main(void)
{
    int i, round, bad = 0, null = 0; size_t n, total = 0; char *p, *q; volatile size_t huge = 2; static void *volatile keep; /* so that no allocation is optimized away */ long double *ld;
    for (round = 0; round < 60000; round++) {
        i = rnd() % SLOTS; n = rnd() % 100 == 0 ? rnd() % 300000 : rnd() % 10 == 0 ? rnd() % 5000 : rnd() % 200 + 1;
        if (!s[i].p) { s[i].p = rnd() % 4 ? malloc(n + 1) : calloc(n / 4 + 1, 4); if (!s[i].p) { null++; continue; } if ((unsigned long)s[i].p % 16) bad++; }
        else { if (!check(i, s[i].n)) bad++; if (rnd() % 3) { free(s[i].p); s[i].p = NULL; continue; } p = realloc(s[i].p, n + 1); if (!p) { null++; continue; } s[i].p = (unsigned char *)p; if ((unsigned long)p % 16) bad++; if (!check(i, n < s[i].n ? n : s[i].n)) bad++; }
        s[i].n = n; s[i].tag = (unsigned char)rnd(); memset(s[i].p, s[i].tag, n);
    }
    for (i = 0; i < SLOTS; i++) if (s[i].p) { if (!check(i, s[i].n)) bad++; free(s[i].p); } printf("%d bad %d null\n", bad, null);
    for (i = 0; i < 200; i++) { p = malloc(5000000); if (!p) { puts("memory is not reused"); break; } p[0] = p[4999999] = 1; free(p); }
    p = malloc(50000); memset(p, 0x55, 50000); free(p); p = calloc(12500, 4); for (i = 0; i < 50000; i++) total += p[i]; printf("calloc sum %d\n", (int)total); free(p);
    p = NULL; for (i = 1; i <= 20000; i += 7) { p = realloc(p, i); p[i - 1] = 'x'; if (i > 7 && p[i - 8] != 'x') bad++; } p = realloc(p, 3); printf("%d %c\n", bad, p[0]); free(p); free(NULL); p = realloc(NULL, 10); strcpy(p, "nine char"); puts(p); free(p);
    p = malloc((size_t)-1 / huge); q = malloc((size_t)-100 * (huge - 1)); keep = p; printf("%d ", keep == NULL); keep = q; printf("%d ", keep == NULL); keep = calloc(huge << 32, huge << 32); printf("%d\n", keep == NULL); p = malloc(100); strcpy(p, "kept"); q = realloc(p, (size_t)-100 * huge); keep = q; printf("%d %s\n", keep == NULL, p); free(p); p = malloc(1); q = malloc(1); printf("%d\n", p != q && p && q); free(q); free(p); ld = malloc(3 * sizeof *ld); ld[2] = 1.5L; printf("%Lg\n", ld[2]); free(ld);
    return 0;
}
