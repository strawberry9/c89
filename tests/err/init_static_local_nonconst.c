/* 6.5.7 constraint: static local initializer must be constant */
int f(int n) { static int x = n; return x; }
