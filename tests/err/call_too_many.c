/* 6.3.2.2 constraint: too many arguments for a prototype */
int g(int);
int f(void) { return g(1, 2); }
