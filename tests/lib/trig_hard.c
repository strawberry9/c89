/* Arguments that are hard for table-driven trigonometric functions: next to
 * the borders between table rows, next to multiples of pi/2, and huge. */
#include <math.h>
#include <stdio.h>

int main(void)
{
    static const double angle[] = {
        1e-10, 0.012271846303085129, 0.78539816339744828,
        1.5707963267948966, 3.1415926535897931, 6.2831853071795862,
        -11.0, 355.0, -103993.0, 410999.99, 411000.01, 1e22,
        6381956970095103e212, -1.7976931348623157e308
    };
    static const double slope[] = {
        1e-10, 0.031249999999999997, 0.03125, 0.99999999999999989, 1.0,
        -1.015625, 31.999999999999996, 32.0, -1e10, 1e300
    };
    static const double sine[] = {
        1e-10, 0.0078124999999999991, 0.0078125, -0.0078125000000000017,
        0.49218749999999994, 0.5, -0.50000000000000011, 0.51546946906780178,
        0.86602540378443865, 0.99999999999999989, -0.99999999999999989, 1.0,
        -1.0
    };
    int i;

    for (i = 0; i < (int)(sizeof angle / sizeof *angle); i++)
        printf("%.17g %.17g %.17g\n", sin(angle[i]), cos(angle[i]),
               tan(angle[i]));
    for (i = 0; i < (int)(sizeof slope / sizeof *slope); i++)
        printf("%.17g\n", atan(slope[i]));
    for (i = 0; i < (int)(sizeof sine / sizeof *sine); i++)
        printf("%.17g %.17g\n", asin(sine[i]), acos(sine[i]));
    return 0;
}
