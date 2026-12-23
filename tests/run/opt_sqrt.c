/* sqrt, which compilers replace by an instruction: errors must still be
 * reported, and the argument evaluated once, only when it should be. */
#include <errno.h>
#include <math.h>
#include <stdio.h>

static int calls;

static double next(double x)
{
    calls++;
    return x;
}

static double length(double x, double y, double z)
{
    return sqrt(x * x + y * y + z * z);
}

static double nested(double x)
{
    return sqrt(1.0 + sqrt(2.0 + sqrt(3.0 + sqrt(x))));
}

static double busy(double a, double b, double c, int n)
{
    double s = 0.0, t = 1.0;
    int i;

    for (i = 0; i < n; i++) {           /* much to keep across the call */
        s += sqrt(a * i + b) * t;
        t = t * 0.5 + sqrt(c) - sqrt(t);
        a += b * 0.25;
    }
    return s + t + a + b + c;
}

static double twin(double (*f)(double), double x)
{
    return f(x) - sqrt(x);
}

static void check(double x)
{
    double r;
    int e;

    errno = 0;
    r = sqrt(x);
    e = errno;
    if (r != r)
        printf("NaN %s\n", e == EDOM ? "EDOM" : "no error");
    else
        printf("%.17g %s\n", r, e ? "error" : "no error");
}

int main(void)
{
    volatile double zero = 0.0;
    double nan;

    check(2.0);
    check(0.25);
    check(5e-324);
    check(1.7976931348623157e308);
    check(-1.0);
    check(-5e-324);
    check(-HUGE_VAL);
    check(HUGE_VAL);
    check(-zero);
    printf("%d\n", 1.0 / sqrt(-zero) < 0.0);
    errno = 0;
    nan = zero / zero;
    check(nan);
    printf("%.17g %.17g\n", length(1.0, 2.0, 3.0), nested(4.0));
    printf("%.12g\n", busy(1.5, 2.5, 0.75, 40));
    printf("%g\n", twin(sqrt, 7.0));
    printf("%g ", sqrt(next(9.0)) + sqrt((int)next(16.0)));
    printf("%d\n", calls);
    printf("%g\n", zero > 1.0 ? sqrt(next(1.0)) : sqrt(sqrt(16)));
    printf("%d\n", calls);
    (void)sqrt(next(-1.0));
    printf("%d %d\n", calls, errno == EDOM);
    return 0;
}
