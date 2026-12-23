/* 6.3.16.1 constraint: incompatible function pointers */
int g(double);
void f(int (*p)(int)) { p = g; }
