/* 6.3.6 constraint: arithmetic on a pointer to function */
int f(int (*p)(void)) { return p + 1 != 0; }
