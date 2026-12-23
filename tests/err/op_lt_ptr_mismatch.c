/* 6.3.8 constraint: relational on incompatible pointers */
int f(int *p, char *q) { return p < q; }
