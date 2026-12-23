/* 6.5.7 constraint: brace-enclosed initializers must be constant even for automatic arrays */
int f(int n) { int a[2] = { 1, n }; return a[0]; }
