/* Hard arguments for sinh, cosh and tanh: tiny, next to the borders between
 * table rows, and next to overflow; and for atan2: quotients next to 1 and to
 * such borders, every quadrant, and sizes whose quotient or product would
 * overflow or underflow. */
#include <errno.h>
#include <math.h>
#include <stdio.h>

int main(void)
{
    static const double t[] = {
        1e-300, 1e-10, 0.0027076061740622863, 0.0027076061740622867,
        0.0054152123481245725, 0.34657359027997264, 1.0, -2.5, 18.5,
        21.999999999999996, 25.0, -40.0, 699.99999999999989, 700.0, -710.0,
        710.47586007394386
    };
    static const double a[][2] = {
        {3.9471692248451364, 3.9471692248451364}, {1.0, 1.0000000000000002},
        {1.0000000000000002, -1.0}, {-1.0, -1.0}, {0.03125, 1.0},
        {0.031249999999999997, -1.0}, {-1.0, 0.03125}, {3.0, 4.0},
        {-5.0, 1e-9}, {1e-9, -5.0}, {1e300, 1e300}, {1e-300, 3e-300},
        {1e200, 1e-200}, {-1e-160, 1e160}, {0.0, -1.0}, {-0.0, -1.0},
        {-0.0, 1.0}, {2.0, 0.0}
    };
    int i;

    for (i = 0; i < (int)(sizeof t / sizeof t[0]); i++)
        printf("%.17g %.17g %.17g\n", sinh(t[i]), cosh(t[i]), tanh(t[i]));
    for (i = 0; i < (int)(sizeof a / sizeof a[0]); i++)
        printf("%.17g\n", atan2(a[i][0], a[i][1]));
    errno = 0;
    printf("%d", sinh(-711.0) == -HUGE_VAL && errno == ERANGE);
    errno = 0;
    printf("%d", cosh(-711.0) == HUGE_VAL && errno == ERANGE);
    errno = 0;
    printf("%d\n", tanh(-1e300) == -1.0 && errno == 0);
    return 0;
}
