/* 6.3.8 constraint: relational on pointers to function */
int f(int (*p)(void), int (*q)(void)) { return p < q; }
