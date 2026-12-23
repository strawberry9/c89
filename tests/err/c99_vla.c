/* 6.5.4.2 constraint: array size must be a constant expression */
int f(int n) { char a[n]; a[0] = 1; return a[0]; }
