/* 6.3.2.2 constraint: fixed arguments missing in a variadic call */
int g(int, char *, ...);
int f(void) { return g(1); }
