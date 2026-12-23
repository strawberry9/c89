/* locale.c - only the "C" locale exists */
#include <limits.h>
#include <locale.h>
#include <string.h>

char *setlocale(int category, const char *name)
{
    if (category < 0 || category > LC_ALL)
        return NULL;
    if (name && *name && strcmp(name, "C") != 0
        && strcmp(name, "POSIX") != 0)
        return NULL;
    return "C";
}

struct lconv *localeconv(void)
{
    static struct lconv lc;

    memset(&lc, CHAR_MAX, sizeof lc);
    lc.decimal_point = ".";
    lc.thousands_sep = lc.grouping = lc.int_curr_symbol = "";
    lc.currency_symbol = lc.mon_decimal_point = lc.mon_thousands_sep = "";
    lc.mon_grouping = lc.positive_sign = lc.negative_sign = "";
    return &lc;
}
