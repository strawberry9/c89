/* 6.3.12 constraint: | needs integral operands */
int f(int *p) { return (p | 1) != 0; }
