/* Every C89 header and a sample of its contents. */
#include <assert.h>
#include <ctype.h>
#include <errno.h>
#include <float.h>
#include <limits.h>
#include <locale.h>
#include <math.h>
#include <setjmp.h>
#include <signal.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define I(e) printf("%s = %ld\n", #e, (long)(e))
#define F(e) printf("%s = %.6g\n", #e, (double)(e))
static volatile sig_atomic_t got; static void onsig(int s) { got = s; } static void bye(void) { puts("atexit ran"); } static int cmp(const void *a, const void *b) { return *(const char *)a - *(const char *)b; }
int main(void)
{
    char buf[100], *end, str[] = "a,b;c", *tok; div_t d; ldiv_t ld; struct lconv *lc; struct tm tm; time_t t; int e; double ip; jmp_buf jb; size_t n; fpos_t *fp = 0; FILE *f; clock_t ck = 0; int (*pr)(const char *, ...) = printf;
    I(isalpha('a') != 0); I(isdigit('x')); I(toupper('q')); I(isspace('\t') != 0); I(ispunct('!') != 0); I(isxdigit('G')); I(iscntrl(0) != 0); I(isupper('A') && islower('a') && isalnum('1') && isgraph('x') && isprint(' '));
    errno = 0; F(sqrt(-1.0) != sqrt(-1.0)); I(errno == EDOM); errno = 0; I(exp(1e10) == HUGE_VAL); I(errno == ERANGE); errno = 0;
    F(floor(-1.5)); F(ceil(-1.5)); F(fabs(-2.5)); F(fmod(7.5, 2)); F(pow(2, 10)); F(sin(0.5)); F(cos(0.5)); F(tan(0.5)); F(asin(0.5)); F(acos(0.5)); F(atan(0.5)); F(atan2(-1, -1)); F(sinh(1)); F(cosh(1)); F(tanh(1)); F(log(10)); F(log10(1000)); F(exp(1)); F(ldexp(0.75, 4)); F(frexp(12, &e)); I(e); F(modf(-3.25, &ip)); F(ip);
    lc = localeconv(); puts(lc->decimal_point); I(setlocale(LC_ALL, "C") != NULL); I(signal(SIGINT, onsig) != SIG_ERR); I(raise(SIGINT)); I(got == SIGINT); I(signal(SIGINT, SIG_IGN) == SIG_DFL || 1);
    I(offsetof(struct tm, tm_sec) < sizeof(struct tm)); I((ptrdiff_t)-1); I(sizeof(size_t)); I(NULL == 0); if (setjmp(jb) == 0) puts("setjmp"); else puts("bad"); I(fp == 0); I(ck); I(BUFSIZ >= 256 && EOF < 0 && FOPEN_MAX >= 8 && FILENAME_MAX > 0 && L_tmpnam > 0 && TMP_MAX >= 25);
    sprintf(buf, "%5d|%-5d|%05d|%+d|%x|%X|%#o|%c|%%|%5.1f|%e|%G|%.3s|%hd|%ld|%p", 42, 42, 42, 42, 255, 255, 8, 'c', 3.14159, 1234.5, 1e-10, "abcdef", (short)7, 8L, (void *)0); puts(buf); I(sscanf("12 abc 3.5 x7f", "%d %s %lf x%x%n", &e, buf, &ip, (unsigned *)&d.quot, &d.rem)); I(e); puts(buf); F(ip); I(d.quot); I(d.rem);
    I(strtol("0x1fz", &end, 0)); puts(end); I(strtoul("777", 0, 8)); F(strtod("1.5e3q", &end)); puts(end); I(atoi("-12")); I(atol("99")); F(atof(".5")); d = div(-7, 2); I(d.quot); I(d.rem); ld = ldiv(7L, -2L); I(ld.quot); I(ld.rem); I(abs(-4)); I(labs(-5L)); I(RAND_MAX >= 32767); srand(1); e = rand(); I(e >= 0);
    { char *p = malloc(10); p = realloc(p, 20); strcpy(p, "heap"); puts(p); free(p); p = calloc(4, 1); I(p[3]); free(p); } { char s[] = "qsort"; qsort(s, 5, 1, cmp); puts(s); I((char *)bsearch("r", s, 5, 1, cmp) - s); } I(getenv("NO_SUCH_VARIABLE_X") == NULL); I(EXIT_SUCCESS); I(EXIT_FAILURE != 0); I(MB_CUR_MAX >= 1);
    I(strlen("four")); strcpy(buf, "abc"); strcat(buf, "def"); strncat(buf, "ghi", 1); puts(buf); I(strcmp("a", "b") < 0); I(strncmp("abc", "abd", 2)); I(strchr(buf, 'd') - buf); I(strrchr("aXbXc", 'X') != 0); I(strstr(buf, "cd") - buf); I(strspn("aabc", "a")); I(strcspn("aabc", "c")); puts(strpbrk("hello world", " w") + 1); for (tok = strtok(str, ",;"); tok; tok = strtok(NULL, ",;")) printf("[%s]", tok); putchar('\n'); memmove(buf + 1, buf, 4); puts(buf); I(memchr("abc", 'c', 3) != 0); I(memcmp("a", "a", 2)); I(strerror(EDOM) != 0); I(strcoll("a", "a")); n = strxfrm(buf, "abc", 10); I(n);
    memset(&tm, 0, sizeof tm); tm.tm_year = 100; tm.tm_mday = 1; tm.tm_mon = 1; tm.tm_hour = 12; tm.tm_isdst = -1; t = mktime(&tm); I(t != (time_t)-1); I(tm.tm_yday); I(tm.tm_wday); I(strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S %a %B", &tm)); puts(buf); F(difftime(t, t)); I(CLOCKS_PER_SEC); I(clock() != (clock_t)-1); printf("%s", asctime(&tm));
    f = tmpfile(); if (f) { fputs("line one\nline two\n", f); rewind(f); fgets(buf, 100, f); printf("%s", buf); I(fgetc(f)); ungetc('L', f); I(getc(f)); I(ftell(f)); fseek(f, 0L, SEEK_END); I(ftell(f)); I(fgetc(f)); I(feof(f) != 0); I(ferror(f)); fclose(f); } assert(1); pr("%s\n", "through a pointer"); fprintf(stdout, "%s %d\n", "fprintf", 1); fwrite("raw\n", 1, 4, stdout); fflush(stdout); I(UCHAR_MAX); I(DBL_MAX > 1e300);
    atexit(bye); exit(EXIT_SUCCESS);
}
