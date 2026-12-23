/* 6.3.2.2 constraint: argument not assignable to the parameter */
int g(int *);
int f(long *p) { return g(p); }
