/* printf: %s %c %n %%, '*', return values, and the whole family. */
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
static int v1(const char *f, ...) { int r; va_list ap; va_start(ap, f); r = vprintf(f, ap); va_end(ap); return r; }
static int v2(FILE *s, const char *f, ...) { int r; va_list ap; va_start(ap, f); r = vfprintf(s, f, ap); va_end(ap); return r; }
static int v3(char *s, const char *f, ...) { int r; va_list ap; va_start(ap, f); r = vsprintf(s, f, ap); va_end(ap); return r; }
int main(void)
{
    char noterm[3], buf[2000], big[600]; int n = -1, r, i; short hn; long ln;
    noterm[0] = 'x'; noterm[1] = 'y'; noterm[2] = 'z';
    printf("[%s][%10s][%-10s][%.2s][%.0s][%.s][%10.3s][%-10.3s][%.10s][%2s]\n", "hello", "hello", "hello", "hello", "hello", "hello", "hello", "hello", "hello", "hello");
    printf("[%s][%5s][%-5s][%.3s][%.3s]\n", "", "", "", "", noterm);
    printf("[%c][%5c][%-5c][%c]\n", 'a', 'b', 'c', 'a' + 256);
    printf("[%%][100%%]\n");
    printf("[%*d][%*d][%-*d][%.*d][%.*d][%*.*d][%0*d]\n", 6, 42, -6, 42, 6, 42, 4, 42, -1, 42, 8, 4, 42, 6, 42);
    printf("[%*s][%-*s][%.*s][%*.*s][%.*f][%*.*e]\n", 7, "ab", 7, "ab", 1, "ab", -7, 1, "ab", 2, 3.14159, 12, 3, 3.14159);
    r = printf("abc%n def%hn\n%ln", &n, &hn, &ln); printf("%d %d %d %ld\n", r, n, hn, ln);
    r = printf("%5d%n%s\n", 3, &n, "tail"); printf("%d %d\n", r, n);
    r = printf("%s", ""); printf("%d\n", r);
    r = sprintf(buf, "%c%c%c", 'a', '\0', 'b'); printf("%d %d %d\n", r, buf[1], buf[2]);
    r = v1("%d %s %g\n", 1, "two", 3.5); printf("%d\n", r); r = v2(stdout, "%ld|%c\n", -5L, 'q'); printf("%d\n", r); r = v3(buf, "%s-%05d", "v3", 42); printf("%d %s\n", r, buf);
    r = fprintf(stdout, "%lu %lx\n", ~0ul, ~0ul); printf("%d\n", r);
    r = sprintf(buf, "%500d|%-500s|%.400d", 7, "left", 9); printf("%d %d %c%c%c %c\n", r, (int)strlen(buf), buf[498], buf[499], buf[500], buf[r - 1]);
    for (i = 0; i < 599; i++) big[i] = 'a' + i % 26; big[599] = 0; r = printf("%s\n", big); printf("%d\n", r); r = sprintf(buf, "%s%.7s", big, big); printf("%d %s\n", r, buf + 590);
    printf("%d %s %c %ld %u %g %x %d %s %f %lu %d\n", 1, "2", '3', 4L, 5u, 6.0, 7, 8, "9", 10.0, 11ul, 12);
    printf("no conversions\n"); printf("tab\there \"quoted\" back\\slash\n"); printf("%s%s%s\n", "a", "b", "c");
    printf("%-+6d|%+-6d|%- 6d|%+06d|%#-8x|%-#8o|\n", 5, 5, 5, 5, 0xabcu, 8u);
    putchar('p'); putc('q', stdout); fputc('r', stdout); puts("s"); fputs("fputs has no newline", stdout); puts(""); printf("%d %d\n", putchar('A') == 'A', fputs("", stdout) >= 0);
    printf("%d\n", fputc(-1 & 0x141, stdout));
    return 0;
}
