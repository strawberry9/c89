/* 6.3.15 constraint: ?: with pointer and nonzero integer */
int f(int a, int *p) { return (a ? p : 1) != 0; }
