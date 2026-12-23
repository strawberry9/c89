/* 6.5 constraint: definition conflicts with the implicit int f() */
int g(void) { return f(1) != 0; }
double f(int a) { return a; }
