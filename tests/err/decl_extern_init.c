/* 6.5.7 constraint: a block-scope extern declaration cannot have an initializer */
int f(void) { extern int x = 1; return x; }
