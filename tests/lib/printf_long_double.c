/* printf: L modifier, 80-bit extended values. */
#include <stdio.h>
#include <float.h>
#define N(a) ((int)(sizeof a / sizeof *a))
int main(void)
{
    static const long double v[] = { 0.0L, -0.0L, 1.0L, 0.1L, -2.5L, 1.0L / 3, 18446744073709551615.0L, 9223372036854775809.0L, 1e19L, 1e-19L, 123456789.987654321L, 0.5L, 1.5L, 3.14159265358979323846264338L, 1e27L, 1e28L, 1e50L, 6.0221e23L };
    static const long double ex[] = { LDBL_MAX, LDBL_MIN, LDBL_EPSILON, 1e4000L, 1e-4000L, 1e-4940L, 3.6e-4951L, 1.1e4932L, 1e310L, 1e-330L }; int i;
    for (i = 0; i < N(v); i++) { printf("%Lf %Le %Lg %LE %LG\n", v[i], v[i], v[i], v[i], v[i]); printf("%.0Lf %.1Lf %.18Lg %.19Lg %.20Lg %.21Lg %.30Lf %.60Le\n", v[i], v[i], v[i], v[i], v[i], v[i], v[i], v[i]); printf("[%+20.3Lf][%-20.3Le][%020.3Lg][%#.0Lf][% Lg]\n", v[i], v[i], v[i], v[i], v[i]); }
    for (i = 0; i < N(ex); i++) printf("%Le %Lg %.20Le %.25Lg\n%.200Le\n", ex[i], ex[i], ex[i], ex[i], ex[i]);
    printf("%Lf %d %f %Lg %s\n", 1.5L, 2, 3.5, 4.5L, "five"); printf("%d %d %d %d %d %d %Lg %d %Lg\n", 1, 2, 3, 4, 5, 6, 7.0L, 8, 9.0L);
    return 0;
}
