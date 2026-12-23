/* div, ldiv, abs, labs, rand, getenv, system, multibyte functions, exit status. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <stddef.h>
int main(int argc, char **argv)
{
    static const int a[] = { 7, -7, 7, -7, 0, INT_MAX, INT_MIN, 6 }, b[] = { 2, 2, -2, -2, 5, 1, 2, 3 }; int i, r1[50], same = 1, big = 0; char cmd[600], mb[MB_LEN_MAX + 10]; wchar_t wc, ws[10]; double mean = 0;
    if (argc > 1) { if (!strcmp(argv[1], "exit")) exit(atoi(argv[2])); if (!strcmp(argv[1], "return")) return atoi(argv[2]); if (!strcmp(argv[1], "abort")) { abort(); } printf("child sees %s, %s\n", getenv("LIBTEST") ? getenv("LIBTEST") : "nothing", argv[2]); exit(EXIT_SUCCESS); }
    for (i = 0; i < 8; i++) { div_t d = div(a[i], b[i]); ldiv_t l = ldiv(a[i] % 1000 * 5000000000L / 3, b[i]); printf("%d %d %ld %ld|", d.quot, d.rem, l.quot, l.rem); } putchar('\n'); printf("%d %d %ld %ld %d\n", abs(-INT_MAX), abs(5), labs(-LONG_MAX), labs(0L), ldiv(LONG_MIN, 10).rem == -8);
    for (i = 0; i < 50; i++) r1[i] = rand(); srand(1); for (i = 0; i < 50; i++) same &= rand() == r1[i]; printf("srand(1) is the default: %d\n", same); srand(77); for (i = 0; i < 50; i++) r1[i] = rand(); srand(77); for (i = 0, same = 1; i < 50; i++) same &= rand() == r1[i]; printf("repeatable: %d\n", same); srand(5); for (i = 0; i < 20000; i++) { int r = rand(); if (r < 0 || r > RAND_MAX) big++; mean += r / (RAND_MAX + 1.0); } printf("%d %d\n", big, mean > 9500 && mean < 10500);
    printf("%d %d\n", system(NULL) != 0, getenv("SURELY_NOT_SET_12") == NULL); fflush(stdout); sprintf(cmd, "LIBTEST='some value' '%s' env 'an arg'", argv[0]); printf("%d\n", system(cmd)); fflush(stdout); sprintf(cmd, "'%s' exit 0", argv[0]); printf("%d ", system(cmd)); sprintf(cmd, "'%s' exit 3", argv[0]); printf("%d ", system(cmd) != 0); sprintf(cmd, "'%s' return 4", argv[0]); printf("%d ", system(cmd) != 0); sprintf(cmd, "'%s' return 0", argv[0]); printf("%d ", system(cmd)); sprintf(cmd, "'%s' abort 0 2>/dev/null", argv[0]); printf("%d\n", system(cmd) != 0);
    printf("%d %d %d %d\n", mblen(NULL, 0), mblen("", 1), mblen("abc", 3), mblen("a", 0)); printf("%d ", mbtowc(&wc, "xyz", 3)); printf("%d ", (int)wc); printf("%d ", mbtowc(NULL, "xyz", 3)); printf("%d ", mbtowc(&wc, "", 1)); printf("%d ", (int)wc); printf("%d %d\n", mbtowc(NULL, NULL, 0), wctomb(NULL, 0)); printf("%d ", wctomb(mb, L'Q')); printf("%c ", mb[0]); printf("%d ", wctomb(mb, 0)); printf("%d\n", mb[0]);
    for (i = 0; i < 10; i++) ws[i] = 99; printf("%d ", (int)mbstowcs(ws, "abcd", 3)); printf("%d %d %d ", (int)ws[0], (int)ws[2], (int)ws[3]); printf("%d ", (int)mbstowcs(ws, "abcd", 10)); printf("%d %d\n", (int)ws[4], (int)ws[5]); memset(mb, '#', 10); printf("%d ", (int)wcstombs(mb, L"wxyz", 3)); printf("%.6s ", mb); printf("%d ", (int)wcstombs(mb, L"wxyz", 9)); printf("%s %d\n", mb, MB_CUR_MAX == 1);
    return 0;
}
