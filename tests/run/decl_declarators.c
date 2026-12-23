/* Complex declarators, abstract declarators, function pointers in all shapes. */
#include <stdio.h>
#include <stdlib.h>
#define I(e) printf("%s = %d\n", #e, (int)(e))
static int add(int a, int b) { return a + b; }
static int mul(int a, int b) { return a * b; }
int (*pick(int which))(int, int) { return which ? add : mul; }
static int arr3[2][3] = { { 1, 2, 3 }, { 4, 5, 6 } };
static int (*retarr(int i))[3] { return &arr3[i]; }
static int (*(*fpa[2])(int))(int, int) = { pick, pick };
static char *(*(*x[3])(void))[5];
static char *strs[5] = { "s0", "s1", "s2", "s3", "s4" };
static char *(*getstrs(void))[5] { return &strs; }
static int apply(int f(int, int), int a, int b) { return f(a, b); }
static int applyv(int (*const *f)(int, int), int n, int v) { int i; for (i = 0; i < n; i++) v = f[i](v, i + 2); return v; }
static int sum2d(int a[][3], int n) { int i, j, s = 0; for (i = 0; i < n; i++) for (j = 0; j < 3; j++) s += a[i][j]; return s; }
static int paramsize(int a[100]) { return sizeof a == sizeof(int *); }
typedef int (*binop)(int, int);
typedef int row[3];
typedef int fn_t(int, int);
static fn_t sub;
static int sub(int a, int b) { return a - b; }
static binop choose(binop a, binop b, int c) { return c ? a : b; }
static void (*sigl(int s, void (*f)(int)))(int) { static void (*old)(int); void (*r)(int) = old; if (s) old = f; return r; }
static void h1(int a) { printf("h1 %d\n", a); }
static int *const cpi = &arr3[0][0];
static const int *volatile pci = &arr3[1][0];
int *const *const ppp = &cpi;
static int (((paren)))[(2)];
static int (parenfn)(int (a)) { return (a); }
static int cmp(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
struct ops { const char *name; int (*fn)(int, int); fn_t *fn2; } table[] = { { "add", add, sub }, { "mul", &mul, add }, { "sub", sub, *mul } };
int main(void)
{
    int (*const local[2])(int, int) = { add, mul }, i, v[] = { 5, 3, 9, 1, 7 };
    row r = { 7, 8, 9 }, *pr = &r, rows[2] = { { 1 }, { 2, 3 } };
    int *(*fpp)(void) = 0, **q, *pp[2];
    extern int main(void);
    fn_t *f = add;
    I(pick(1)(3, 4)); I((*pick(0))(3, 4)); I(fpa[1](0)(5, 6)); I((*(*fpa[0])(1))(5, 6));
    I((*retarr(1))[2]); I(retarr(0)[1][0]);
    x[1] = getstrs; puts((*x[1]())[3]); puts((*(*x[1])())[4]); I((*x[1]())[2][1]);
    I(apply(add, 8, 9)); I(apply(&mul, 8, 9)); I(applyv(local, 2, 10)); I(sum2d(arr3, 2)); I(paramsize(0));
    I((*pr)[1]); I(sizeof rows); I(rows[1][1]); I(rows[0][2]); I(sizeof(row)); I(sizeof(row *)); I(sizeof(int (*)[3])); I(sizeof(int *[3]));
    I(sizeof(int (*(*)(void))[3])); I(sizeof(char *(*[4])(int, char *))); I(sizeof(char[3][5])); I(fpp == 0);
    I(sub(9, 4)); I(choose(add, sub, 0)(9, 4)); I(f(1, 1)); I((***f)(1, 2)); I(((int (*)(int, int))(void (*)(void))mul)(6, 7));
    I(sigl(1, h1) == 0); sigl(0, 0)(5); (*sigl(0, 0))(6);
    I(*cpi); I(pci[1]); I(**ppp); paren[1] = 3; I(paren[1]); I(parenfn(4)); I(main != 0);
    pp[0] = v; pp[1] = v + 2; q = pp; I(*q[1]); I((*q)[1]); I(**(q + 1));
    qsort(v, 5, sizeof v[0], cmp); for (i = 0; i < 5; i++) printf("%d ", v[i]); putchar('\n');
    for (i = 0; i < 3; i++) printf("%s %d %d\n", table[i].name, table[i].fn(12, 4), (*table[i].fn2)(12, 4));
    return 0;
}
