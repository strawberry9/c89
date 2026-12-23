#include <stdio.h>
#define CHECK(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); failures++; } } while (0)
extern int failures; long clobber(long a, long b, double x); double dclobber(double a, float b); int leaf(int); long apply(long (*f)(long, long), long a, long b); struct four { long a, b, c, d; }; struct four mk4(long a); long depth(int n, long (*f)(long, long)); double lots(double a, int n);
