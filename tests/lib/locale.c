/* setlocale and localeconv: the C locale is in effect at start-up. */
#include <locale.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>
#include <stdlib.h>
static void conv(void) { struct lconv *l = localeconv(); printf("[%s][%s][%s][%s][%s][%s][%s][%s][%s][%s] %d%d%d%d%d%d%d%d\n", l->decimal_point, l->thousands_sep, l->grouping, l->int_curr_symbol, l->currency_symbol, l->mon_decimal_point, l->mon_thousands_sep, l->mon_grouping, l->positive_sign, l->negative_sign, l->int_frac_digits == CHAR_MAX, l->frac_digits == CHAR_MAX, l->p_cs_precedes == CHAR_MAX, l->p_sep_by_space == CHAR_MAX, l->n_cs_precedes == CHAR_MAX, l->n_sep_by_space == CHAR_MAX, l->p_sign_posn == CHAR_MAX, l->n_sign_posn == CHAR_MAX); }
int main(void)
{
    static const int cat[] = { LC_ALL, LC_COLLATE, LC_CTYPE, LC_MONETARY, LC_NUMERIC, LC_TIME }; int i, k; char save[100];
    for (i = 0; i < 6; i++) { printf("%s ", setlocale(cat[i], NULL)); for (k = 0; k < i; k++) if (cat[i] == cat[k]) printf("same number! "); } putchar('\n'); conv();
    for (i = 0; i < 6; i++) { printf("%s ", setlocale(cat[i], "C")); printf("%d ", setlocale(cat[i], "no_SUCH.locale-name") == NULL); printf("%s ", setlocale(cat[i], NULL)); } putchar('\n'); strcpy(save, setlocale(LC_ALL, NULL)); setlocale(LC_NUMERIC, "C"); printf("%d\n", setlocale(LC_ALL, save) != NULL); conv(); printf("%.1f %g\n", 1.5, atof("2.5")); return 0;
}
