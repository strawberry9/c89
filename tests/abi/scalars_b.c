#include "scalars.h"
int failures;
signed char ret_sc(int x) { return x; } unsigned char ret_uc(int x) { return x; } short ret_s(int x) { return x; } unsigned short ret_us(int x) { return x; }
int ret_i(int x) { return x; } unsigned ret_u(unsigned x) { return x; } long ret_l(long x) { return x; } unsigned long ret_ul(unsigned long x) { return x; }
float ret_f(double x) { return x; } double ret_d(double x) { return x; } long double ret_ld(long double x) { return x; } void *ret_p(void *p) { return p; }
long narrow(signed char a, unsigned char b, short c, unsigned short d, int e, unsigned f, long g, char h, short i, unsigned char j) { return a + b * 2L + c * 3L + d * 4L + e * 5L + f * 6L + g + h * 8L + i * 9L + j * 10L; }
double floats(float a, double b, float c, long double d, float e, float f, double g, float h, float i, float j, double k, long double l, float m) { return a - b + c - d + e - f + g - h + i - j + k - l + m; }
double mixed(char a, float b, long c, double d, unsigned short e, long double f, int *g, float h, unsigned i, double j, short k, char l, long m, float n, float o, float p, float q, float r) { return a + b + c + d + e + f + *g + h + i + j + k + l + m + n + o + p + q + r; }
int many(int a, int b, int c, int d, int e, int f, int g, int h, int i, int j, int k, int l, int m, int n, int o) { return a + b * 2 + c * 3 + d * 4 + e * 5 + f * 6 + g * 7 + h * 8 + i * 9 + j * 10 + k * 11 + l * 12 + m * 13 + n * 14 + o * 15; }
void out(int *a, double *b, const char **c, long double *d) { *a = 42; *b = 4.25; *c = "ok"; *d = 1.0L / 3; }
enum color rotate(enum color c, enum color *old) { *old = c; return c == BLUE ? RED : (enum color)(c + 1); }
