/* 6.5 constraint: two declarations with no linkage in the same scope */
int f(void) { int a = 0; int a = 1; return a; }
