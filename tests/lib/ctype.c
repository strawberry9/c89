/* ctype.h in the C locale: every value of unsigned char and EOF, as functions and as macros. */
#include <ctype.h>
#include <stdio.h>
#include <locale.h>
typedef int fn(int);
int main(void)
{
    static const struct { const char *name; fn *f; } t[] = { { "isalnum", isalnum }, { "isalpha", isalpha }, { "iscntrl", iscntrl }, { "isdigit", isdigit }, { "isgraph", isgraph }, { "islower", islower }, { "isprint", isprint }, { "ispunct", ispunct }, { "isspace", isspace }, { "isupper", isupper }, { "isxdigit", isxdigit } };
    int i, c, start, bad = 0;
    for (i = 0; i < 11; i++) { printf("%s:", t[i].name); for (c = -1, start = -2; c <= 256; c++) { int v = c < 256 && t[i].f(c); if (v && start == -2) start = c; if (!v && start != -2) { printf(" %d-%d", start, c - 1); start = -2; } } putchar('\n'); }
    for (c = EOF; c < 256; c++) {
        if (tolower(c) != (tolower)(c) || toupper(c) != (toupper)(c)) bad++; if (tolower(c) != c) putchar(tolower(c)); if (toupper(c) != c) putchar(toupper(c));
        if (!isalnum(c) != !(isalpha(c) || isdigit(c)) || !isalpha(c) != !(isupper(c) || islower(c)) || !isgraph(c) != !(isalnum(c) || ispunct(c)) || !isprint(c) != !(isgraph(c) || c == ' ') || (iscntrl(c) && isprint(c)) || !isspace(c) != !(c == ' ' || (c >= '\t' && c <= '\r')) || (!isxdigit(c)) != !(isdigit(c) || (toupper(c) >= 'A' && toupper(c) <= 'F'))) bad++;
    }
    putchar('\n'); c = 'a' - 1; if (isalpha(++c) && c == 'a' && toupper(c++) == 'A' && c == 'b') puts("argument evaluated once"); printf("%d bad\n", bad);
    return 0;
}
