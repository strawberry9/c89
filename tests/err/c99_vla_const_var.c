/* 6.5.4.2 constraint: a const object is not a constant expression */
int f(void) { const int n = 3; char a[n]; a[0] = 1; return a[0]; }
