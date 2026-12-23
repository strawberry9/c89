/* Input items that are only the beginning of a matching sequence are matching failures (4.9.6.2),
   and are consumed. glibc accepts or handles some of these differently; the expected output here
   follows the standard, and scanf_strict.glibc has what glibc prints. */
#include <stdio.h>
#include <string.h>
static void rest(FILE *f) { int c; printf(" rest [");  while ((c = getc(f)) != EOF) putchar(c); printf("]\n"); }
static FILE *with(const char *s) { FILE *f = tmpfile(); fputs(s, f); rewind(f); return f; }
int main(void)
{
    static const char *const fl[] = { "100ergs", "1e+z", "1.5e", ".", "-.e5", "+x", "2.5e-", "12", "7.e1x", ".5e1.", "1e5e5" }, *const in[] = { "0x", "0xz", "-0xg", "0x1g", "+-5", "0", "09", "-", "12-3" };
    int i, n, count; float quant; double d; char units[21], item[21], s[21]; unsigned u; FILE *f;
    /* the example of the standard */
    f = with("2 quarts of oil\n-12.8degrees Celsius\nlots of luck\n10.0LBS     of\nfertilizer\n100ergs of energy\n");
    while (!feof(f) && !ferror(f)) { quant = 0; strcpy(units, "-"); strcpy(item, "-"); count = fscanf(f, "%f%20s of %20s", &quant, units, item); fscanf(f, "%*[^\n]"); printf("%d %g %s %s\n", count, quant, units, item); }
    fclose(f);
    for (i = 0; i < (int)(sizeof fl / sizeof *fl); i++) { f = with(fl[i]); d = -1; n = fscanf(f, "%lf", &d); printf("%-8s %%lf %d %g", fl[i], n, n == 1 ? d : 0.0); rest(f); fclose(f); }
    for (i = 0; i < (int)(sizeof in / sizeof *in); i++) { int v = -1; f = with(in[i]); n = fscanf(f, "%i", &v); printf("%-8s %%i  %d %d", in[i], n, n == 1 ? v : 0); rest(f); f = freopen("scanf.tmp", "w+", f); fputs(in[i], f); rewind(f); u = 1; n = fscanf(f, "%x", &u); printf("%-8s %%x  %d %u", in[i], n, n == 1 ? u : 0); rest(f); fclose(f); remove("scanf.tmp"); }
    n = sscanf("12e3x", "%3lf%20s", &d, s); printf("%d\n", n); n = sscanf("0x1", "%2i%20s", &i, s); printf("%d\n", n); n = sscanf("1e+5", "%3f", &quant); printf("%d\n", n); n = sscanf("-5", "%1d", &i); printf("%d\n", n); n = sscanf("3 0x", "%d%x", &i, &u); printf("%d\n", n); n = sscanf("ab", "%5c", s); printf("%d\n", n); /* %5c matches exactly five characters */
    return 0;
}
