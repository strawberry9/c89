#include <stdio.h>
#define CHECK(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); failures++; } } while (0)
extern int failures;
signed char ret_sc(int x); unsigned char ret_uc(int x); short ret_s(int x); unsigned short ret_us(int x);
int ret_i(int x); unsigned ret_u(unsigned x); long ret_l(long x); unsigned long ret_ul(unsigned long x);
float ret_f(double x); double ret_d(double x); long double ret_ld(long double x); void *ret_p(void *p);
long narrow(signed char a, unsigned char b, short c, unsigned short d, int e, unsigned f, long g, char h, short i, unsigned char j);
double floats(float a, double b, float c, long double d, float e, float f, double g, float h, float i, float j, double k, long double l, float m);
double mixed(char a, float b, long c, double d, unsigned short e, long double f, int *g, float h, unsigned i, double j, short k, char l, long m, float n, float o, float p, float q, float r);
int many(int a, int b, int c, int d, int e, int f, int g, int h, int i, int j, int k, int l, int m, int n, int o);
void out(int *a, double *b, const char **c, long double *d);
enum color { RED, GREEN, BLUE }; enum color rotate(enum color c, enum color *old);
