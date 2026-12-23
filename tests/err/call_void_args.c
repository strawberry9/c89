/* 6.3.2.2 constraint: arguments passed to f(void) */
int g(void);
int f(void) { return g(1); }
