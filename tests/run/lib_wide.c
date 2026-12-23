/* Wide characters and multibyte functions of C89. */
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#define I(e) printf("%s = %ld\n", #e, (long)(e))
static const wchar_t ws[] = L"wide \t\"str\"" L"\0x"; static wchar_t fixed[4] = L"abcd", padded[6] = L"xy"; wchar_t *wp = L"pointer" + 2; struct { wchar_t a[3]; int n; } st[2] = { { L"ab", 1 }, L"cd", 2 }; wchar_t *tab[] = { L"one", L"" };
static int wlen(const wchar_t *s) { int n = 0; while (*s++) n++; return n; }
int main(void)
{
    wchar_t loc[] = L"loc", c = L'z', buf[10]; char mb[20]; int i;
    I(sizeof ws / sizeof *ws); I(wlen(ws)); I(ws[5]); I(ws[6]); I(ws[12]); I(fixed[3]); I(padded[1]); I(padded[5]); I(*wp); I(wlen(wp)); I(st[1].a[1]); I(st[1].n); I(wlen(tab[0]) + wlen(tab[1])); I(sizeof loc); I(c); I(L"abc"[1]); I(L'\x7fffffff'); I(-L'\1'); I(L'a' == 'a'); I(sizeof L'a' == sizeof(wchar_t));
    I(mbstowcs(buf, "hello", 10)); I(wlen(buf)); I(buf[1]); I(wcstombs(mb, L"back", sizeof mb)); puts(mb); I(mbtowc(&c, "q", 1)); I(c); I(wctomb(mb, L'w')); I(mb[0]); I(mblen("a", 1)); I(mblen("", 1));
    for (i = 0; i < 3; i++) loc[i]++; for (i = 0; loc[i]; i++) printf("%c", (char)loc[i]); putchar('\n');
    return 0;
}
