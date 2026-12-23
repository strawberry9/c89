/* 6.3.15 constraint: ?: with incompatible pointers */
int f(int a, int *p, char *q) { return (a ? p : q) != 0; }
