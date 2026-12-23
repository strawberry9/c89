/* qsort and bsearch: sizes, element widths, adversarial orders, comparison via static state. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned long seed = 1, ncmp; static unsigned rnd(void) { seed = seed * 6364136223846793005ul + 1442695040888963407ul; return (unsigned)(seed >> 33); }
static size_t width; static int cmpint(const void *a, const void *b) { int x = *(const int *)a, y = *(const int *)b; ncmp++; return (x > y) - (x < y); } static int cmpbytes(const void *a, const void *b) { return memcmp(a, b, width); } static int rev(const void *a, const void *b) { return cmpint(b, a); } static int huge_(const void *a, const void *b) { return cmpint(a, b) * 2147483647; } static int strp(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); } static int keycmp(const void *k, const void *e) { return *(const char *)k - **(const char *const *)e; }
static int arr[20000], copy[20000]; static unsigned char w[100 * 130];
static int order(int kind, int i, int n) { switch (kind) { case 0: return i; case 1: return n - i; case 2: return 5; case 3: return i % 2; case 4: return i < n / 2 ? i : n - i; case 5: return (int)(rnd() % 10); case 6: return (i * 7) % (n + 1); default: return (int)rnd() - 1000000000; } }
int main(void)
{
    static const int sizes[] = { 0, 1, 2, 3, 4, 5, 7, 8, 9, 16, 33, 100, 1000, 20000 }; int s, k, i, n, bad = 0, *p; const char *words[] = { "pear", "fig", "apple", "kiwi", "banana", "date" }; char key; const char **q; unsigned long sum;
    for (s = 0; s < 14; s++) for (k = 0; k < 8; k++) { n = sizes[s]; for (sum = 0, i = 0; i < n; i++) { copy[i] = arr[i] = order(k, i, n); sum += (unsigned long)arr[i] * arr[i]; } ncmp = 0; qsort(arr, n, sizeof *arr, k == 7 ? huge_ : cmpint); if (n == 20000 && ncmp > 20000ul * 60) printf("order %d: %s comparisons\n", k, "too many"); for (i = 1; i < n; i++) if (arr[i - 1] > arr[i]) bad++; for (i = 0; i < n; i++) sum -= (unsigned long)arr[i] * arr[i]; if (sum != 0) bad++; if (n && n <= 1000) { for (i = 0; i < n; i++) { p = bsearch(&copy[i], arr, n, sizeof *arr, cmpint); if (!p || *p != copy[i]) bad++; } i = 2147483647; if (bsearch(&i, arr, n, sizeof *arr, cmpint)) bad++; } qsort(arr, n, sizeof *arr, rev); for (i = 1; i < n; i++) if (arr[i - 1] < arr[i]) bad++; }
    printf("%d bad\n", bad);
    for (width = 1; width <= 100; width++) { unsigned long h = 0, h2 = 0; for (i = 0; i < (int)width * 130; i++) w[i] = rnd() % 7; for (i = 0; i < 130; i++) { unsigned long e = 7; for (k = 0; k < (int)width; k++) e = e * 31 + w[i * width + k]; h += e * e; } qsort(w, 130, width, cmpbytes); for (i = 0; i < 130; i++) { unsigned long e = 7; for (k = 0; k < (int)width; k++) e = e * 31 + w[i * width + k]; h2 += e * e; if (i && memcmp(w + (i - 1) * width, w + i * width, width) > 0) bad++; } if (h != h2) bad++; } printf("%d bad\n", bad);
    qsort((void *)words, 6, sizeof *words, strp); for (i = 0; i < 6; i++) printf("%s ", words[i]); key = 'f'; q = bsearch(&key, words, 6, sizeof *words, keycmp); printf("%s ", q ? *q : "none"); key = 'z'; printf("%d %d\n", bsearch(&key, words, 6, sizeof *words, keycmp) == NULL, bsearch(&key, words, 0, sizeof *words, keycmp) == NULL);
    return 0;
}
