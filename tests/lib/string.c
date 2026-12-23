/* string.h against simple reference loops, at all small sizes and alignments. */
#include <stdio.h>
#include <string.h>
#define CHECK(c) do { if (!(c)) { if (failures++ < 20) printf("line %d: %s (a=%d b=%d n=%d)\n", __LINE__, #c, a, b, n); } } while (0)
static int failures, a, b, n; static unsigned char x[400], y[400], z[400]; static int sign(int v) { return (v > 0) - (v < 0); }
static void setup(void) { int i; for (i = 0; i < 400; i++) { x[i] = (unsigned char)(i * 37 + 11); y[i] = z[i] = 0xEE; } }
static int same(const unsigned char *p, const unsigned char *q, int k) { while (k--) if (*p++ != *q++) return 0; return 1; }
int main(void)
{
    char s[100], t[100], *p; int i, k; static const char abc[] = "abcabcabd";
    for (a = 0; a < 17; a++) for (b = 0; b < 17; b++) for (n = 0; n < 150; n += n < 40 ? 1 : 13) {
        setup(); for (i = 0; i < n; i++) z[b + i] = x[a + i]; CHECK(memcpy(y + b, x + a, n) == y + b); CHECK(same(y, z, 400)); CHECK(memcmp(y + b, x + a, n) == 0);
        if (n) { y[b + n / 2] ^= 0x80; CHECK(sign(memcmp(y + b, x + a, n)) == (y[b + n / 2] > x[a + n / 2] ? 1 : -1)); CHECK(memcmp(y + b, x + a, n / 2) == 0); }
        setup(); for (i = 0; i < 400; i++) z[i] = x[i]; for (i = 0; i < n; i++) z[b + i] = x[a + i]; CHECK(memmove(x + b, x + a, n) == x + b); CHECK(same(x, z, 400));
        setup(); for (i = 0; i < n; i++) z[a + i] = (unsigned char)b; CHECK(memset(y + a, b + 256, n) == y + a); CHECK(same(y, z, 400));
        if (b < 4) { setup(); for (i = 0; i < n; i++) x[a + i] = 'a' + i % 7; x[a + n] = 0; CHECK(strlen((char *)x + a) == (size_t)n); CHECK(strcpy((char *)y + b, (char *)x + a) == (char *)y + b); CHECK(same(y + b, x + a, n + 1) && y[b + n + 1] == 0xEE); CHECK(strcmp((char *)y + b, (char *)x + a) == 0); y[b + n] = 200; y[b + n + 1] = 0; CHECK(strcmp((char *)y + b, (char *)x + a) > 0); CHECK(strcmp((char *)x + a, (char *)y + b) < 0); CHECK(strncmp((char *)x + a, (char *)y + b, n) == 0); CHECK(strncmp((char *)x + a, (char *)y + b, n + 1) < 0); CHECK(strchr((char *)y + b, 200) == (char *)y + b + n); CHECK(strchr((char *)x + a, 0) == (char *)x + a + n); CHECK(strchr((char *)x + a, 'z') == NULL); CHECK(strrchr((char *)y + b, 200) == (char *)y + b + n); CHECK(memchr(y + b, 200, n + 1) == y + b + n); CHECK(memchr(y + b, 200, n) == NULL); }
    }
    a = b = n = 0;
    for (n = 0; n < 12; n++) { memset(s, '#', sizeof s); CHECK(strncpy(s, "hello", n) == s); for (i = 0; i < 14; i++) t[i] = i >= n ? '#' : i < 5 ? "hello"[i] : 0; CHECK(memcmp(s, t, 14) == 0); strcpy(s, "ab"); memset(s + 3, '#', 20); CHECK(strncat(s, "hello", n) == s); CHECK(strlen(s) == (size_t)(2 + (n < 5 ? n : 5))); CHECK(strncmp(s + 2, "hello", n) == 0); CHECK(s[strlen(s) + 1] == '#'); }
    strcpy(s, "one"); CHECK(strcat(s, " two") == s); puts(strcat(s, "")); CHECK(sign(strcmp("\200", "\177")) == 1); CHECK(sign(strncmp("a\200", "a\1", 2)) == 1); CHECK(sign(memcmp("\377", "\1", 1)) == 1); CHECK(strcmp("", "") == 0); CHECK(strcmp("", "a") < 0); CHECK(strncmp("a", "b", 0) == 0); CHECK(strncmp("ab\0c", "ab\0d", 4) == 0); CHECK(memcmp("ab\0c", "ab\0d", 4) < 0);
    CHECK(strstr(abc, "abcabd") == abc + 3); CHECK(strstr(abc, "") == abc); CHECK(strstr(abc, "abd") == abc + 6); CHECK(strstr(abc, "x") == NULL); CHECK(strstr("", "a") == NULL); CHECK(strstr("aaab", "aab") != NULL); CHECK(strstr("ab", "abc") == NULL); CHECK(strstr("aabaabaaab", "aabaaab") != NULL && strlen(strstr("aabaabaaab", "aabaaab")) == 7); CHECK(*strstr("x", "") == 'x');
    for (i = 0; i < 90; i++) s[i] = "ab"[i % 7 == 6]; s[90] = 0; strcpy(t, s + 21); t[30] = 0; CHECK(strstr(s, t) == s); t[29] ^= 3; p = strstr(s, t); CHECK(p == NULL);
    CHECK(strspn("aabbc", "ab") == 4); CHECK(strspn("abc", "") == 0); CHECK(strspn("", "abc") == 0); CHECK(strspn("abc", "cba") == 3); CHECK(strcspn("hello", "ol") == 2); CHECK(strcspn("hello", "") == 5); CHECK(strcspn("hello", "xyz") == 5); CHECK(strcspn("\377a", "\377") == 0); p = "hello"; CHECK(strpbrk(p, "ol") == p + 2); CHECK(strpbrk(p, "") == NULL); CHECK(strpbrk(p, "xyz") == NULL); CHECK(strrchr(p, 'l') == p + 3); CHECK(strrchr(p, 'h') == p); CHECK(strrchr(p, 0) == p + 5); CHECK(strrchr(p, 'z') == NULL); CHECK(strchr(p, 'l') == p + 2); CHECK(strchr(p, 'l' + 256) == p + 2); CHECK(memchr("a\0b", 'b', 3) != NULL); CHECK(memchr("abc", 0, 3) == NULL);
    strcpy(s, "?a???b,,,#c"); printf("[%s]", strtok(s, "?")); printf("[%s]", strtok(NULL, ",")); printf("[%s]", strtok(NULL, "#,")); printf("[%d]\n", strtok(NULL, "?") == NULL); strcpy(s, ",,,"); printf("%d %d\n", strtok(s, ",") == NULL, strtok(NULL, ",") == NULL); strcpy(s, "  a b  c "); for (p = strtok(s, " "); p; p = strtok(NULL, " ")) printf("<%s>", p); putchar('\n'); strcpy(s, "whole"); printf("%s\n", strtok(s, "")); 
    k = (int)strxfrm(NULL, "abc", 0); CHECK(k == 3); k = (int)strxfrm(s, "abcdef", 100); CHECK(k == 6 && !strcmp(s, "abcdef")); CHECK(sign(strcoll("a", "b")) == -1 && strcoll("x", "x") == 0 && sign(strcoll("b", "B")) == 1); CHECK(strerror(0) != NULL && strerror(1)[0] && strerror(12345) != NULL); strcpy(s, "overlap"); memmove(s + 2, s, 8); CHECK(!strcmp(s, "ovoverlap")); memmove(s, s + 2, 8); CHECK(!strcmp(s, "overlap"));
    printf("%d failures\n", failures); return 0;
}
