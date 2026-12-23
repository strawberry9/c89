/* Linkage, tentative definitions, composite types, extern in blocks. */
#include <stdio.h>
#define I(e) printf("%s = %d\n", #e, (int)(e))
int a; int a; extern int a; int a = 3; int a; extern int a;
static int b; static int b; static int b = 4; extern int b;
extern int c; int c;
static int d; int *pd = &d; static int d;
extern int arr[]; int arr[4]; extern int arr[]; int (*parr)[4] = &arr;
int tent[3]; int *ptent = &tent[1];
extern const char msg[]; const char msg[] = "hello";
struct s tents; struct s { int v; }; struct s tents;
static int f(void); extern int f(void); static int f(void) { return 7; }
int g(); int g(int); int g(x) int x; { return x + 8; }
int comp(int (*)[], int (*)(void)); int comp(int (*)[3], int (*)()); int comp(int (*p)[3], int (*q)(void)) { return (*p)[2] + q(); }
extern int late(void); static int call_late(void) { return late(); } int late(void) { return 9; }
extern int only_declared_never_used; extern int never_defined(void);
static int shadow_static = 30;
static int counter(void) { static int n = 0, *p = &n; *p += 2; return n; }
static int counter2(void) { static int n = 100; return n++; }
static int blockext(void)
{
    extern int a, late(void); int r = a + late();
    { int a = 100; { extern int a; r += a; } r += a; }
    { int shadow_static = 1; r += shadow_static; }
    { extern int hidden; r += hidden; }
    return r + shadow_static;
}
int hidden = 1000;
static const int cs = 5; static int uses_cs(void) { return cs * 2; }
int main(void)
{
    extern int c; int v3[3]; int late2();
    v3[0] = 1; v3[1] = 2; v3[2] = 3;
    I(a); I(b); I(c); I(*pd); *pd = 5; I(d); I(arr[3]); (*parr)[3] = 6; I(arr[3]); I(sizeof arr); I(tent[1]); I(*ptent); I(msg[4]); I(sizeof msg);
    I(tents.v); I(f()); I(g(1)); I(comp(&v3, f)); I(call_late()); I(counter()); I(counter()); I(counter2()); I(counter2()); I(blockext()); I(uses_cs()); I(late2(3));
    return 0;
}
int late2(n) { return n * 2; }
