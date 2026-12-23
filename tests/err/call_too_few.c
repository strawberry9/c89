/* 6.3.2.2 constraint: too few arguments for a prototype */
int g(int, int);
int f(void) { return g(1); }
