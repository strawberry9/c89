/* Hard arguments for asin and acos: next to the borders between table rows,
 * to 1/2, where the method changes, to 0 and to 1. */
#include <errno.h>
#include <math.h>
#include <stdio.h>

int main(void)
{
    static const double x[] = {
        0.01171875, 0.999725341796875, -0.01953125, 0.999237060546875,
        0.12890625, -0.966766357421875, 0.24609375, 0.878875732421875,
        -0.46484375, 0.567840576171875, 0.49609375, -0.507781982421875, 0.5,
        0.5000000000000001, -0.49999999999999994, 0.9999999999999999,
        0.9999990463256836, -0.9999999999990905, 0.96875, 0.9687499999999999,
        -0.9687500000000001, 1e-30, 2e-30, -1e-300, 5e-324, 0.00390625,
        -0.003906250000000001, 0.464843751, 0.5077819844062501,
        -0.7071067811865476, 1.0
    };
    int i;

    for (i = 0; i < (int)(sizeof x / sizeof x[0]); i++)
        printf("%.17g %.17g\n", asin(x[i]), acos(x[i]));
    printf("%.17g %d\n", acos(-1.0), 1.0 / asin(-0.0) < 0.0);
    errno = 0;
    asin(1.0000000000000002);
    printf("%d", errno == EDOM);
    errno = 0;
    acos(-1.0000000000000002);
    printf("%d\n", errno == EDOM);
    return 0;
}
